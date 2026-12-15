#ifndef FILE_FACTORY_H
#define FILE_FACTORY_H

#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "file/jsonParameters.h"

namespace File {

    /**
     * \brief Build the objects of one base class (selectors, mutators, steps...) from their settings in an evolution file.
     *
     * Each type of the file (e.g. "TournamentSelector") has a builder: a function reading the settings of the object and returning it.
     * The factory of each base class registers the default types of the library in its constructor (e.g. Selection::SelectorFactory),
     * new types are added with add.
     *
     * \code
     * loader.selectors.add("MySelector", [](File::JsonParameters& parameters) {
     *     return std::make_unique<MySelector>(parameters.getSize("size"), parameters.getString("name", "MySelector"));
     * });
     * \endcode
     *
     * A factory whose builders build objects of another factory (e.g. the metric read by an assigner) receives it in its constructor.
     * A factory cannot be copied: its builders may refer to it.
     *
     * \tparam Base the base class of the objects.
     */
    template <typename Base> class Factory {
      public:
        /// Function building an object from its settings.
        using Builder = std::function<std::unique_ptr<Base>(JsonParameters& parameters)>;

        /**
         * \brief Constructor.
         *          
         * \param[in] kind what the factory builds, in the errors (e.g. "selector").
         */
        explicit Factory(std::string kind) : kind{std::move(kind)} {}

        /// A factory cannot be copied: its builders may refer to it.
        Factory(const Factory&) = delete;

        /// A factory cannot be copied: its builders may refer to it.
        Factory& operator=(const Factory&) = delete;

        /// Default polymorphic destructor.
        virtual ~Factory() = default;

        /**
         * \brief Register a type.
         *
         * \param[in] type the type, as written in the file.
         * \param[in] builder the function building the objects of the type.
         * \throw std::runtime_error if the builder is null or if the type is already registered.
         */
        void add(const std::string& type, Builder builder)
        {
            if(builder == nullptr) {
                throw std::runtime_error("File::Factory::add: the builder of the " + this->kind + " type '" + type + "' is null");
            }
            if(!this->builders.emplace(type, std::move(builder)).second) {
                throw std::runtime_error("File::Factory::add: the " + this->kind + " type '" + type + "' is already registered");
            }
        }

        /**
         * \brief Return true if the type is registered.
         *
         * \param[in] type the type, as written in the file.
         */
        bool has(const std::string& type) const
        {
            return this->builders.count(type) > 0;
        }

        /// Return the registered types, in alphabetical order.
        std::vector<std::string> types() const
        {
            std::vector<std::string> names;
            for(const auto& entry: this->builders) {
                names.push_back(entry.first);
            }
            return names;
        }

        /**
         * \brief Build an object with the builder of its type, then check that every setting was read.
         *
         * \param[in] parameters the settings, with the type of the object.
         * \return the object.
         * \throw std::runtime_error if the type is unknown, if a setting is missing, unknown or wrong, or if the builder returns null.
         */
        virtual std::unique_ptr<Base> build(JsonParameters& parameters) const
        {
            const std::string& type = parameters.getType();
            typename std::map<std::string, Builder>::const_iterator it = this->builders.find(type);
            if(it == this->builders.end()) {
                std::string known;
                for(const auto& entry: this->builders) {
                    known += (known.empty() ? "" : ", ") + entry.first;
                }
                throw std::runtime_error(parameters.getLocation() + ": unknown " + this->kind + " type '" + type + "' (known: " + known + ")");
            }
            std::unique_ptr<Base> object = it->second(parameters);
            if(object == nullptr) {
                throw std::runtime_error(parameters.getLocation() + ": the " + this->kind + " type '" + type + "' built nothing");
            }
            parameters.checkAllRead();
            return object;
        }

      protected:
        /// What the factory builds, in the errors.
        std::string kind;

        /// Builders of the registered types.
        std::map<std::string, Builder> builders;
    };

}; // namespace File

#endif // FILE_FACTORY_H
