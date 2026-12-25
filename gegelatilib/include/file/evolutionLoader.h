#ifndef FILE_EVOLUTION_LOADER_H
#define FILE_EVOLUTION_LOADER_H

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "evolution/evolutionData.h"
#include "evolution/module.h"
#include "evolution/steps/logColumnFactory.h"
#include "evolution/steps/stepFactory.h"
#include "file/configNode.h"
#include "file/factory.h"
#include "file/parameters.h"
#include "fitnessAssignment/assignerFactory.h"
#include "metrics/metricFactory.h"
#include "metrics/metricMap.h"
#include "mutation/mutatorFactory.h"
#include "reproduction/reproducerFactory.h"
#include "selection/selectorFactory.h"

namespace File {

    /**
     * \brief Load into a module the components and the steps of an evolution described by a YAML file.
     *
     * The file has one or two sections: "components", the list of the components built from the file (selectors, mutators, assigners, metric
     * templates...), and "module", the module of the evolution: its steps, in order, its initialization, and its finalization, run after
     * the last generation. A step of type "Module" holds other steps, so modules nest. Almost every setting has a default value, so this is a complete evolution:
     *
     * \code
     * components:
     *   - MetricMapTemplate
     *   - DefaultAssigner
     *   - RandomSelector
     *   - TruncationSelector
     *   - Replicator
     *   - PointMutator
     * module:
     *   initialization:
     *     - CreateGenerator
     *     - InitPopulation
     *     - InitialEvaluation
     *     - AssignFitness
     *   steps:
     *     - ParentSelection: {selector: RandomSelector}
     *     - Reproduce
     *     - Mutate
     *     - ConcatIndividuals
     *     - Evaluate
     *     - AssignFitness
     *     - SurvivorSelection: {selector: TruncationSelector}
     *     - BasicLog
     * \endcode
     *
     * By default, the steps exchange the data of Evolution::BasicEvolutionConfig (Population, Parents, Offspring, Candidates...), and use the only
     * component of the kind they need. If there are several of them, as the selectors here, the name must be given.
     *
     * Each object is written "Type: {settings}", the type selecting its builder, and the settings of the builder, named as the parameters of the C++
     * constructors. Every step accepts a "period" (see Evolution::Module::setPeriod).
     *
     * To know what is really run, load can export the complete configuration: the file with the default value of every setting absent from it,
     * marked "# default". It can be loaded again. To export a module built or changed in C++, see EvolutionExporter.
     *
     * The file is loaded into a module, whose data hold what the file cannot build, set in C++ before: the problem, the representations
     * (an LGP needs its instructions), a novelty assigner and its descriptor... The file refers to them by their names in the data.
     * The file overrides the steps, the initialization and the finalization of the module. Its components are added to the data of the module, in which their
     * names must be free.
     * Lambda steps are added to the loaded module (see Evolution::Module::insertAfter).
     *
     * \code
     * std::shared_ptr<Evolution::Module> root = std::make_shared<Evolution::Module>("Experiment");
     * root->getData().set<Evaluation::Problem>("Problem", problem);
     * root->getData().set<const Representations::Representation>("LGP", representation);
     *
     * File::EvolutionLoader loader;
     * loader.load("evolution.yaml", root);
     * root->addSubModule(loader.loadModule("log.yaml")); // Without a module given, a new one is returned.
     * root->evolve(100, seed);
     * \endcode
     *
     * There is one factory per kind of object (selectors, mutators, reproducers, assigners, metrics, steps, log columns), each with the default types
     * of the library (see e.g. Selection::SelectorFactory). New types are registered in the factories:
     *
     * \code
     * loader.selectors.add("MySelector", [](File::Parameters& parameters) {
     *     return std::make_unique<MySelector>(parameters.getSize("size"));
     * });
     * \endcode
     *
     * The type of a component selects the factory building it, so a type is registered in one factory only. Components are stored under their
     * name, the default name of their class if not given (e.g. "TruncationSelector"), and the steps read them by name. One component of another
     * kind is built by the loader:
     * - MetricMapTemplate: name = "trainingMetricTemplate", metrics (list of metrics, the one of the problem by default). Two metrics with the same hash are measured once (see Metrics::Metric::hash).
     *
     * Metrics are not components: a template lists its metrics, and an assigner describes the metric it reads, which is built to get its hash.
     */
    class EvolutionLoader {
      public:
        /// Factory of the metrics.
        Metrics::MetricFactory metrics;

        /// Factory of the selectors.
        Selection::SelectorFactory selectors;

        /// Factory of the mutators.
        Mutation::MutatorFactory mutators;

        /// Factory of the reproducers.
        Reproduction::ReproducerFactory reproducers;

        /// Factory of the assigners, which builds the metrics they read with the metric factory.
        FitnessAssignment::AssignerFactory assigners{this->metrics};

        /// Factory of the columns of the logs.
        Evolution::LogColumnFactory logColumns;

        /// Factory of the steps, which builds metrics and log columns with the metric and log column factories.
        Evolution::StepFactory steps{this->metrics, this->logColumns};

        /// Default polymorphic destructor.
        virtual ~EvolutionLoader() = default;

        /**
         * \brief Build the components of a file and store them in some data.
         *
         * The section "module" of the file is ignored. Nothing is stored if the file has no section "components".
         *
         * \param[in] path path of the YAML file.
         * \param[in,out] data the data receiving the components, e.g. the data of a module.
         * \throw std::runtime_error if the file cannot be read, if an object of the file is wrong, or if a
         * component has the name of a data already stored. The error gives the location of the object, after its path, e.g. "components[3].Replicator".
         */
        void loadComponents(const std::string& path, Evolution::EvolutionData& data) const;

        /**
         * \brief Load the module of a file into a module, replacing its steps, its initialization and its finalization.
         *
         * The name and the period are replaced if the file gives them. The section "components" of the file, if any, is ignored.
         * The module may be partially loaded if an error is thrown.
         *
         * \param[in] path path of the YAML file.
         * \param[in] module the module to fill, a new one by default.
         * \return the module.
         * \throw std::runtime_error if the file cannot be read, if it has no section "module", or if an object of the file
         * is wrong. The error gives the location of the object, after its path, e.g. "module.steps[3].Select".
         */
        std::shared_ptr<Evolution::Module> loadModule(const std::string& path, std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>()) const;

        /**
         * \brief Load the components of a file, if it has some, into the data of a module, then its module, see loadComponents and loadModule.
         *
         * The complete configuration can be exported, with the default value of every setting absent from the file. The objects set in C++ are only
         * exported by name, and the changes made to the module after the load are not exported (see EvolutionExporter for them).
         *
         * \code
         * loader.load("evolution.yaml", root, "results/evolution_complete.yaml");
         * \endcode
         *
         * \param[in] path path of the YAML file.
         * \param[in] module the module to fill, a new one by default.
         * \param[in] exportPath path of the exported file, replaced if it exists, empty to export nothing.
         * \return the module.
         * \throw std::runtime_error if the file cannot be loaded, see loadComponents and loadModule, if the export cannot be written, or if it would
         * replace the loaded file.
         */
        std::shared_ptr<Evolution::Module> load(const std::string& path, std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>(),
                                                const std::string& exportPath = "") const;

      private:
        /**
         * \brief Read a YAML file and check its sections.
         *
         * \param[in] path path of the YAML file.
         * \return the content of the file.
         * \throw std::runtime_error if the file cannot be read, if it is not valid YAML, or if it has an unknown section.
         */
        std::shared_ptr<ConfigNode> readFile(const std::string& path) const;

        /// Build the components of a file already read, see the public loadComponents.
        void loadComponents(const std::string& path, const std::shared_ptr<ConfigNode>& file, Evolution::EvolutionData& data) const;

        /// Load the module of a file already read, see the public loadModule.
        void loadModule(const std::string& path, const std::shared_ptr<ConfigNode>& file, Evolution::Module& module) const;

        /**
         * \brief Build a component with the factory of its type, and store it in the data.
         *
         * \param[in] parameters the settings, with the type of the component.
         * \param[in,out] data the data receiving the component.
         * \throw std::runtime_error if the type is unknown or registered in several factories, if a setting is missing, unknown or wrong,
         * or if a data has its name.
         */
        void buildComponent(Parameters& parameters, Evolution::EvolutionData& data) const;

        /**
         * \brief Set the name, the period, the initialization, the steps and the finalization of a module without steps from its settings.
         *
         * \param[in] parameters the settings of the module.
         * \param[in,out] module the filled module.
         * \throw std::runtime_error if a step cannot be built, or if a setting is unknown or wrong.
         */
        void loadSteps(Parameters& parameters, Evolution::Module& module) const;

        /**
         * \brief Build a step with the step factory, called once per step of the file.
         *
         * A step of type "Module" is built here, with the steps it holds (see loadSteps).
         *
         * \param[in] parameters the settings, with the type of the step.
         * \return the step.
         * \throw std::runtime_error if the type is unknown, if a setting is missing, unknown or wrong, or if the builder returns null.
         */
        std::shared_ptr<Evolution::Module> buildStep(Parameters& parameters) const;

        /**
         * \brief Create a MetricMapTemplate from its list of metrics, the default fitness metric of the problem if there is no list.
         *
         * \param[in] parameters the settings of the template.
         * \return the template.
         * \throw std::runtime_error if the setting is missing, or if a metric cannot be built.
         */
        std::shared_ptr<Metrics::MetricMapTemplate> createMetricMapTemplate(Parameters& parameters) const;

        /**
         * \brief Check that no data has the name of a new component.
         *
         * \param[in] name name of the component.
         * \param[in] data the data receiving the component.
         * \param[in] parameters the settings of the component, for the location of the error.
         * \throw std::runtime_error if a data has the name.
         */
        void checkNameIsFree(const std::string& name, const Evolution::EvolutionData& data, const Parameters& parameters) const;
    };

}; // namespace File

#endif // FILE_EVOLUTION_LOADER_H
