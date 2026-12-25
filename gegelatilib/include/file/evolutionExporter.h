#ifndef FILE_EVOLUTION_EXPORTER_H
#define FILE_EVOLUTION_EXPORTER_H

#include <cstdint>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

#include "evolution/evolutionData.h"
#include "evolution/module.h"
#include "file/configNode.h"
#include "file/evolutionLoader.h"
#include "file/exportedSettings.h"
#include "file/factory.h"

namespace File {

    /**
     * \brief Export the architecture of any module in a YAML file: its steps, its initialization, its finalization, and its components, with all their settings.
     *
     * The module can be built in C++, loaded from a file, or loaded then changed. The file can be read by an EvolutionLoader, and gives the same
     * steps.
     *
     * \code
     * std::shared_ptr<Evolution::Module> evolution = config.buildModule();
     * File::EvolutionLoader loader;
     * File::EvolutionExporter(loader).write(*evolution, "architecture.yaml");
     * \endcode
     *
     * What only exists in C++ cannot be written. It is listed in the comments at the beginning of the file: the problems, the representations, the
     * generators and the components without exporter must be set in the data before the load, and the steps without exporter (e.g. a LambdaStep) must
     * be removed from the file or registered in the loader.
     *
     * The type and the settings of an object are given by the factories of the loader: they export each class with the type it was registered with
     * (see Factory::add).
     */
    class EvolutionExporter {
      public:
        /**
         * \brief Constructor.
         *
         * \param[in] loader the loader which will read the files: its factories give the known types. It must outlive this.
         */
        explicit EvolutionExporter(const EvolutionLoader& loader) : loader{loader} {}

        /**
         * \brief Export a module.
         *
         * \param[in] module the exported module.
         * \param[in] path path of the file, replaced if it exists.
         * \throw std::runtime_error if the file cannot be written.
         */
        void write(const Evolution::Module& module, const std::string& path);

      private:
        /// The loader which will read the files.
        const EvolutionLoader& loader;

        /// Data of the exported module.
        const Evolution::EvolutionData* data = nullptr;

        /// What the file does not hold, written in its comments.
        std::vector<std::string> notes;

        /// Return the name of a class without its namespaces, for the objects without exporter.
        std::string className(const std::type_info& type) const;

        /**
         * \brief Return an object with its type and its settings: "Type: {name, settings}".
         *
         * Without exporter, its class is written instead of its type, without settings, and a note is added.
         *
         * \param[in] object the object.
         * \param[in] name name of the object, not written if it is empty.
         * \param[in] factory the factory exporting the object.
         */
        template <typename Base> std::shared_ptr<File::ConfigNode> exportObject(const Base& object, const std::string& name, const Factory<Base>& factory);

        /// Return a metric from its hash: one of the metric templates of the data, or a type without settings. Null if it is unknown.
        std::shared_ptr<ConfigNode> findMetric(uint64_t hash);

        /// Return the components of the data.
        std::shared_ptr<ConfigNode> exportComponents();

        /// Add the components of a base class to a list, or a note for the ones without exporter.
        template <typename Base> void addComponents(ConfigNode& components, const Factory<Base>& factory);

        /// Add the initialization, the steps and the finalization of a module to its settings.
        void addSteps(const Evolution::Module& module, ConfigNode& settings);

        /// Return a list of steps, e.g. the initialization.
        std::shared_ptr<ConfigNode> exportSteps(const std::vector<std::shared_ptr<Evolution::Module>>& steps);

        /// Return a step, or a column of a log.
        std::shared_ptr<ConfigNode> exportStep(const Evolution::Module& step);

        /// Add a note listing names, if there are some.
        void addNote(const std::string& text, const std::vector<std::string>& names);
    };

}; // namespace File

#endif // FILE_EVOLUTION_EXPORTER_H
