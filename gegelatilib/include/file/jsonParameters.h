#ifndef FILE_JSON_PARAMETERS_H
#define FILE_JSON_PARAMETERS_H

#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Json {
    class Value;
}

namespace File {

    /**
     * \brief Settings of one object of an evolution file (a component, a step or a metric), read by the builder of its type (see File::Factory).
     *
     * An object is written {"Type": {settings}}, or only "Type" if it has no settings (see getType).
     *
     * The getters check the type of each setting and throw an error giving its location in the file, e.g.
     * "module.steps[3].nbSelected: expected a non-negative integer". A getter with a default value makes the setting optional.
     * Each setting read is recorded: once the builder built its object, the factory checks that every setting of the object was read
     * (see checkAllRead), so that a misspelled setting is an error instead of being ignored.
     *
     * \code
     * loader.selectors.add("MyTournament", [](File::JsonParameters& parameters) {
     *     return std::make_unique<Selection::TournamentSelector>(parameters.getSize("sizeTournament"), parameters.getBool("replacement", true),
     *         parameters.getString("name", "MyTournament"));
     * });
     * \endcode
     *
     * The parameters refer to the document being loaded: they are only valid during the load.
     */
    class JsonParameters {
      public:
        /**
         * \brief Constructor.
         *
         * \param[in] object the JSON object holding the settings. It must outlive the parameters.
         * \param[in] location location of the object in the file, e.g. "module.steps[3].Select", empty for the whole file.
         * \param[in] type type of the object, empty if it has none (e.g. the whole file).
         * \throw std::runtime_error if the value is not a JSON object.
         */
        JsonParameters(const Json::Value& object, std::string location, std::string type = "")
            : object{&object}, location{std::move(location)}, type{std::move(type)}
        {
            this->checkObject();
        }

        /// Return the location of the object in the file, e.g. "module.steps[3].Select".
        const std::string& getLocation() const { return this->location; }

        /// Return the type of the object, e.g. "Select", which selects its builder. Empty if it has none.
        const std::string& getType() const { return this->type; }

        /**
         * \brief Return true if the object has the setting.
         *
         * The setting is not recorded as read.
         *
         * \param[in] key name of the setting.
         */
        bool has(const std::string& key) const;

        /**
         * \brief Return a text setting.
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a text.
         */
        std::string getString(const std::string& key);

        /**
         * \brief Return an optional text setting.
         *
         * \param[in] key name of the setting.
         * \param[in] defaultValue value returned if the setting is missing.
         * \throw std::runtime_error if the setting is not a text.
         */
        std::string getString(const std::string& key, const std::string& defaultValue);

        /**
         * \brief Return a list of texts.
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a list of texts.
         */
        std::vector<std::string> getStrings(const std::string& key);

        /**
         * \brief Return a number.
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a number.
         */
        double getDouble(const std::string& key);

        /**
         * \brief Return an optional number.
         *
         * \param[in] key name of the setting.
         * \param[in] defaultValue value returned if the setting is missing.
         * \throw std::runtime_error if the setting is not a number.
         */
        double getDouble(const std::string& key, double defaultValue);

        /**
         * \brief Return a size or a count.
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a non-negative integer.
         */
        size_t getSize(const std::string& key);

        /**
         * \brief Return an optional size or count.
         *
         * \param[in] key name of the setting.
         * \param[in] defaultValue value returned if the setting is missing.
         * \throw std::runtime_error if the setting is not a non-negative integer.
         */
        size_t getSize(const std::string& key, size_t defaultValue);

        /**
         * \brief Return a 64-bit integer, e.g. a seed.
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a non-negative integer.
         */
        uint64_t getUInt64(const std::string& key);

        /**
         * \brief Return an optional 64-bit integer, e.g. a seed.
         *
         * \param[in] key name of the setting.
         * \param[in] defaultValue value returned if the setting is missing.
         * \throw std::runtime_error if the setting is not a non-negative integer.
         */
        uint64_t getUInt64(const std::string& key, uint64_t defaultValue);

        /**
         * \brief Return a boolean.
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not true or false.
         */
        bool getBool(const std::string& key);

        /**
         * \brief Return an optional boolean.
         *
         * \param[in] key name of the setting.
         * \param[in] defaultValue value returned if the setting is missing.
         * \throw std::runtime_error if the setting is not true or false.
         */
        bool getBool(const std::string& key, bool defaultValue);

        /**
         * \brief Return the settings of an object held by this one, e.g. the metric read by an assigner.
         *
         * Whoever reads the object checks it with checkAllRead (File::Factory::build does).
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not an object with its type.
         */
        JsonParameters getObject(const std::string& key);

        /**
         * \brief Return the settings of a list of objects held by this one, e.g. the steps of a module.
         *
         * Whoever reads the objects checks them with checkAllRead (File::Factory::build does).
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a list of objects with their types.
         */
        std::vector<JsonParameters> getObjects(const std::string& key);

        /**
         * \brief Check that every setting of the object was read.
         *
         * \throw std::runtime_error naming the settings not read, e.g. a misspelled setting.
         */
        void checkAllRead() const;

        /**
         * \brief Return an error about a setting, located in the file, for the factories to throw.
         *
         * \code
         * throw parameters.error("mode", "expected TRAINING, VALIDATION or TESTING");
         * \endcode
         *
         * \param[in] key name of the setting.
         * \param[in] message the error.
         */
        std::runtime_error error(const std::string& key, const std::string& message) const;

      private:
        /// The JSON object holding the settings.
        const Json::Value* object;

        /// Location of the object in the file.
        std::string location;

        /// Type of the object, empty if it has none.
        std::string type;

        /// Settings read by the getters.
        std::set<std::string> readKeys;

        /// Return the location of a setting in the file.
        std::string path(const std::string& key) const;

        /**
         * \brief Return the settings of an object written {"Type": {settings}}, or "Type" without settings.
         *
         * \param[in] value the object, with its type.
         * \param[in] location location of the object in the file, without its type.
         * \throw std::runtime_error if the value is not written this way.
         */
        static JsonParameters readTyped(const Json::Value& value, const std::string& location);

        /// Return a setting, recorded as read, or throw if it is missing.
        const Json::Value& read(const std::string& key);

        /**
         * \brief Check that the settings are a JSON object.
         *
         * \throw std::runtime_error if the value is not a JSON object.
         */
        void checkObject() const;
    };

}; // namespace File

#endif // FILE_JSON_PARAMETERS_H
