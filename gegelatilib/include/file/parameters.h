#ifndef FILE_PARAMETERS_H
#define FILE_PARAMETERS_H

#include <cstdint>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "evolution/evolutionData.h"
#include "file/configNode.h"

namespace File {

    /**
     * \brief Settings of one object of an evolution file (a component, a step or a metric), read by the builder of its type (see File::Factory).
     *
     * An object is written "Type: {settings}", or only "Type" if it has no settings (see getType).
     *
     * The getters check the type of each setting and throw an error giving its location in the file, e.g.
     * "module.steps[3].nbSelected: expected a non-negative integer (line 12)". A getter with a default value makes the setting optional: the default value
     * is added to the settings when it is used, to export the complete configuration (see EvolutionLoader::load).
     * Each setting read is recorded: once the builder built its object, the factory checks that every setting of the object was read
     * (see checkAllRead), so that a misspelled setting is an error instead of being ignored.
     *
     * \code
     * loader.selectors.add("MyTournament", [](File::Parameters& parameters) {
     *     return std::make_unique<Selection::TournamentSelector>(parameters.getSize("sizeTournament"), parameters.getBool("replacement", true),
     *         parameters.getString("name", "MyTournament"));
     * });
     * \endcode
     *
     * The parameters refer to the file being loaded, which they complete with the default values.
     */
    class Parameters {
      public:
        /**
         * \brief Constructor.
         *
         * \param[in] object the object holding the settings.
         * \param[in] location location of the object in the file, e.g. "module.steps[3].Select", empty for the whole file.
         * \param[in] type type of the object, empty if it has none (e.g. the whole file).
         * \param[in] data the data of the module being loaded, in which getDataName finds the default names, null for none. They must outlive this.
         * \throw std::runtime_error if the value is not an object.
         */
        Parameters(std::shared_ptr<ConfigNode> object, std::string location, std::string type = "", const Evolution::EvolutionData* data = nullptr)
            : object{std::move(object)}, location{std::move(location)}, type{std::move(type)}, data{data}
        {
            this->checkObject();
        }

        /// Return the location of the object in the file, e.g. "module.steps[3].Select".
        const std::string& getLocation() const { return this->location; }

        /// Return the type of the object, e.g. "Select", which selects its builder. Empty if it has none.
        const std::string& getType() const { return this->type; }

        /// Return the data of the module being loaded, with the objects set in C++ and the components already built. Null if there are none.
        const Evolution::EvolutionData* getData() const { return this->data; }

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
         * \brief Return an optional list of texts.
         *
         * \param[in] key name of the setting.
         * \param[in] defaultValues texts returned if the setting is missing.
         * \throw std::runtime_error if the setting is not a list of texts.
         */
        std::vector<std::string> getStrings(const std::string& key, const std::vector<std::string>& defaultValues);

        /**
         * \brief Return the name of an object of the data, e.g. the mutator of a step. It is optional if the data hold a single object of this kind.
         *
         * \code
         * parameters.getDataName<Mutation::Mutator>("mutator");
         * \endcode
         *
         * \tparam T the type with which the object is stored in the data (see Evolution::EvolutionData::set).
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is not a text, or if it is missing and the data do not hold exactly one object of this kind.
         */
        template <typename T> std::string getDataName(const std::string& key)
        {
            return this->getDataName(key, (this->data != nullptr) ? this->data->namesOf<T>() : std::vector<std::string>());
        }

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
        Parameters getObject(const std::string& key);

        /**
         * \brief Add an object as the default value of a setting, if the setting is missing.
         *
         * \param[in] key name of the setting.
         * \param[in] type type of the object, whose settings have their default values.
         */
        void addDefaultObject(const std::string& key, const std::string& type);

        /**
         * \brief Add a list of one object as the default value of a setting, if the setting is missing.
         *
         * \param[in] key name of the setting.
         * \param[in] type type of the object, whose settings have their default values.
         */
        void addDefaultObjects(const std::string& key, const std::string& type);

        /**
         * \brief Return the settings of a list of objects held by this one, e.g. the steps of a module.
         *
         * Whoever reads the objects checks them with checkAllRead (File::Factory::build does).
         *
         * \param[in] key name of the setting.
         * \throw std::runtime_error if the setting is missing or is not a list of objects with their types.
         */
        std::vector<Parameters> getObjects(const std::string& key);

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

        /**
         * \brief Return an error about the object itself, located in the file.
         *
         * \param[in] message the error.
         */
        std::runtime_error error(const std::string& message) const;

      private:
        /// The object holding the settings.
        std::shared_ptr<ConfigNode> object;

        /// Location of the object in the file.
        std::string location;

        /// Type of the object, empty if it has none.
        std::string type;

        /// The data of the module being loaded, null for none.
        const Evolution::EvolutionData* data;

        /// Settings read by the getters.
        std::set<std::string> readKeys;

        /// Return a text setting which is the name of a data, the only candidate if the setting is missing.
        std::string getDataName(const std::string& key, const std::vector<std::string>& candidates);

        /// Return an object without settings, "Type: {}".
        std::shared_ptr<ConfigNode> makeTyped(const std::string& type) const;

        /// Return the location of a setting in the file.
        std::string path(const std::string& key) const;

        /**
         * \brief Return the settings of an object written "Type: {settings}", or "Type" without settings.
         *
         * \param[in,out] value the object, with its type. "Type" is replaced by "Type: {}", to receive the default values.
         * \param[in] location location of the object in the file, without its type.
         * \throw std::runtime_error if the value is not written this way.
         */
        Parameters readTyped(ConfigNode& value, const std::string& location) const;

        /// Return a setting, recorded as read, or throw if it is missing.
        ConfigNode& read(const std::string& key);

        /// Return the text of a number or of a boolean, recorded as read, empty if the setting is not a text without quotes.
        std::string readUnquoted(const std::string& key);

        /// Add a default value to the settings.
        void addDefault(const std::string& key, const std::string& text);

        /// Return the end of an error message: the line of a value of the file, nothing for a default value.
        std::string lineText(const ConfigNode& value) const;

        /**
         * \brief Check that the settings are an object.
         *
         * \throw std::runtime_error if the value is not an object.
         */
        void checkObject() const;
    };

}; // namespace File

#endif // FILE_PARAMETERS_H
