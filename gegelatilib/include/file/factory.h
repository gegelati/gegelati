#ifndef FILE_FACTORY_H
#define FILE_FACTORY_H

#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

#include "file/exportedSettings.h"
#include "file/parameters.h"

namespace File {

    /**
     * \brief Build the objects of one base class (selectors, mutators, steps...) from their settings in an evolution file, and export them.
     *
     * Each type of the file (e.g. "TournamentSelector") has a builder: a function reading the settings of the object and returning it. It can also
     * have an exporter, its mirror: a function writing the settings of an object with the names read by the builder.
     * The factory of each base class registers the default types of the library in its constructor (e.g. Selection::SelectorFactory),
     * new types are added with add.
     *
     * \code
     * loader.selectors.add<MySelector>("MySelector",
     *     [](File::Parameters& parameters) {
     *         return std::make_unique<MySelector>(parameters.getSize("size"), parameters.getString("name", "MySelector"));
     *     },
     *     [](const MySelector& selector, File::ExportedSettings& settings) {
     *         settings.set("size", selector.getSize());
     *     });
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
        using Builder = std::function<std::unique_ptr<Base>(Parameters& parameters)>;

        /// Function writing the settings of an object of class T, its name excepted.
        template <typename T> using Exporter = std::function<void(const T& object, ExportedSettings& settings)>;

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
         * \brief Add a type to the types the factory can build, without exporter: its objects cannot be exported.
         *
         * Nothing is built here: the builder is only stored under the name of the type. It is called later by build, each time an object of
         * this type is found in the file.
         *
         * \param[in] type the name of the type, as written in the file (e.g. "TournamentSelector").
         * \param[in] builder the function reading the settings of an object of this type and returning the object.
         * \throw std::runtime_error if the builder is null or if the type was already added.
         */
        void add(const std::string& type, Builder builder)
        {
            if(builder == nullptr) {
                throw std::runtime_error("File::Factory::add: the builder of the " + this->kind + " type '" + type + "' is null");
            }
            if(this->has(type)) {
                throw std::runtime_error("File::Factory::add: the " + this->kind + " type '" + type + "' is already registered");
            }
            this->builders[type] = builder;
        }

        /**
         * \brief Add a type to the types the factory can build and export.
         *
         * An object is exported with this type if its class is exactly T. So a class has one exported type, the other types building it are added
         * without exporter.
         *
         * \tparam T the class of the objects of this type.
         * \param[in] type the name of the type, as written in the file (e.g. "TournamentSelector").
         * \param[in] builder the function reading the settings of an object of this type and returning the object.
         * \param[in] exporter the function writing the settings read by the builder, its name excepted. It writes nothing if there are none.
         * \throw std::runtime_error if a function is null, if the type was already added, or if the class already has an exported type.
         */
        template <typename T> void add(const std::string& type, Builder builder, Exporter<T> exporter)
        {
            if(exporter == nullptr) {
                throw std::runtime_error("File::Factory::add: the exporter of the " + this->kind + " type '" + type + "' is null");
            }
            const typename std::map<std::type_index, ExportedType>::const_iterator it = this->exportedTypes.find(typeid(T));
            if(it != this->exportedTypes.end()) {
                throw std::runtime_error("File::Factory::add: the class of the " + this->kind + " type '" + type + "' is already exported as '"
                                         + it->second.type + "'");
            }
            this->add(type, std::move(builder));
            this->exportedTypes[typeid(T)] = ExportedType{type, [exporter](const Base& object, ExportedSettings& settings) {
                exporter(static_cast<const T&>(object), settings);
            }};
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
        virtual std::unique_ptr<Base> build(Parameters& parameters) const
        {
            const std::string& type = parameters.getType();
            typename std::map<std::string, Builder>::const_iterator it = this->builders.find(type);
            if(it == this->builders.end()) {
                std::string known;
                for(const auto& entry: this->builders) {
                    known += (known.empty() ? "" : ", ") + entry.first;
                }
                throw parameters.error("unknown " + this->kind + " type '" + type + "' (known: " + known + ")");
            }
            std::unique_ptr<Base> object = it->second(parameters);
            if(object == nullptr) {
                throw parameters.error("the " + this->kind + " type '" + type + "' built nothing");
            }
            parameters.checkAllRead();
            return object;
        }

        /// Return true if a type exports the class of an object.
        bool canExport(const Base& object) const
        {
            return this->exportedTypes.count(typeid(object)) > 0;
        }

        /**
         * \brief Export an object with the exporter of its class, the mirror of build.
         *
         * \param[in] object the object.
         * \param[in,out] settings receive the settings of the object, its name excepted.
         * \return the type of the object, as written in the file, empty if no type exports its class. Nothing is written in this case.
         */
        std::string exportObject(const Base& object, ExportedSettings& settings) const
        {
            const typename std::map<std::type_index, ExportedType>::const_iterator it = this->exportedTypes.find(typeid(object));
            if(it == this->exportedTypes.end()) {
                return "";
            }
            it->second.exporter(object, settings);
            return it->second.type;
        }

      protected:
        /// Type of the objects of a class, with its exporter.
        struct ExportedType {
            /// Name of the type, as written in the file.
            std::string type;

            /// Function writing the settings of the objects.
            Exporter<Base> exporter;
        };

        /// What the factory builds, in the errors.
        std::string kind;

        /// Builders of the registered types.
        std::map<std::string, Builder> builders;

        /// Exported type of each class.
        std::map<std::type_index, ExportedType> exportedTypes;
    };

}; // namespace File

#endif // FILE_FACTORY_H
