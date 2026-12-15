#ifndef FILE_EVOLUTION_LOADER_H
#define FILE_EVOLUTION_LOADER_H

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "evolution/evolutionData.h"
#include "evolution/module.h"
#include "evolution/steps/logColumnFactory.h"
#include "evolution/steps/stepFactory.h"
#include "file/jsonParameters.h"
#include "fitnessAssignment/assignerFactory.h"
#include "graphBased/genotypeGenerator.h"
#include "metrics/metricFactory.h"
#include "metrics/metricMap.h"
#include "mutation/mutatorFactory.h"
#include "reproduction/reproducerFactory.h"
#include "selection/selectorFactory.h"

namespace File {

    /**
     * \brief Load into a module the components and the steps of an evolution described by a JSON file.
     *
     * A file has one or two sections: "components", the list of the components built from the file (selectors, mutators, assigners,
     * metric templates...), and "module", the module of the evolution: its steps, in order, and its initialization.
     * A step of type "Module" holds other steps, so modules nest. Each object has a "type", which selects its builder,
     * and the settings of the builder, named as the parameters of the C++ constructors. A parameter with a default value in C++ is
     * optional, with the same default. Every step accepts a "period" (see Evolution::Module::setPeriod). Comments are allowed.
     *
     * \code
     * {
     *     "components": [
     *         {"type": "MetricMapTemplate", "name": "trainingMetricTemplate", "metrics": [{"type": "RewardsMetric"}]},
     *         {"type": "DefaultAssigner", "metric": {"type": "RewardsMetric"}},
     *         {"type": "TruncationSelector"}
     *     ],
     *     "module": {
     *         "type": "Module", "name": "Evolution",
     *         "initialization": [{"type": "InitPopulation", "individuals": "Population", ...}],
     *         "steps": [{"type": "Select", "candidates": ["Population", "Offspring"], ...}]
     *     }
     * }
     * \endcode
     *
     * The file is loaded into a module, whose data hold what the file cannot build, set in C++ before: the problem, the representations
     * (an LGP needs its instructions), a novelty assigner and its descriptor... The file refers to them by their names in the data.
     * The file overrides the steps and the initialization of the module. Its components are added to the data of the module, in which their
     * names must be free.
     * Lambda steps are added to the loaded module (see Evolution::Module::insertAfter).
     *
     * \code
     * std::shared_ptr<Evolution::Module> root = std::make_shared<Evolution::Module>("Experiment");
     * root->getData().set<Evaluation::Problem>("Problem", problem);
     * root->getData().set<const Representations::Representation>("LGP", representation);
     *
     * File::EvolutionLoader loader;
     * loader.load("evolution.json", root);
     * root->addSubModule(loader.loadModule("log.json")); // Without a module given, a new one is returned.
     * root->evolve(100, seed);
     * \endcode
     *
     * There is one factory per kind of object (selectors, mutators, reproducers, assigners, metrics, steps, log columns), each with the default types
     * of the library (see e.g. Selection::SelectorFactory). New types are registered in the factories:
     *
     * \code
     * loader.selectors.add("MySelector", [](File::JsonParameters& parameters) {
     *     return std::make_unique<MySelector>(parameters.getSize("size"));
     * });
     * \endcode
     *
     * The type of a component selects the factory building it, so a type is registered in one factory only. Components are stored under their
     * name, the default name of their class if not given (e.g. "TruncationSelector"), and the steps read them by name. Two components of other
     * kinds are built by the loader:
     * - MetricMapTemplate: name, metrics (list of metrics). Two metrics with the same hash are measured once (see Metrics::Metric::hash).
     * - GenotypeGenerator: name, representation (name of a representation in the data).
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
         * \param[in] path path of the JSON file.
         * \param[in,out] data the data receiving the components, e.g. the data of a module.
         * \throw std::runtime_error if the file cannot be read, if an object of the file is wrong, or if a
         * component has the name of a data already stored. The error gives the location of the object, after its path, e.g. "components[3]".
         */
        void loadComponents(const std::string& path, Evolution::EvolutionData& data) const;

        /**
         * \brief Load the module of a file into a module, replacing its steps and its initialization.
         *
         * The name and the period are replaced if the file gives them. The section "components" of the file, if any, is ignored.
         * The module may be partially loaded if an error is thrown.
         *
         * \param[in] path path of the JSON file.
         * \param[in] module the module to fill, a new one by default.
         * \return the module.
         * \throw std::runtime_error if the file cannot be read, if it has no section "module" of type "Module", or if an object of the file
         * is wrong. The error gives the location of the object, after its path, e.g. "module.steps[3]".
         */
        std::shared_ptr<Evolution::Module> loadModule(const std::string& path, std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>()) const;

        /**
         * \brief Load the components of a file, if it has some, into the data of a module, then its module, see loadComponents and loadModule.
         *
         * \param[in] path path of the JSON file.
         * \param[in] module the module to fill, a new one by default.
         * \return the module.
         * \throw std::runtime_error if the file cannot be loaded, see loadComponents and loadModule.
         */
        std::shared_ptr<Evolution::Module> load(const std::string& path, std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>()) const;

      private:
        /**
         * \brief Read a JSON file and check its sections.
         *
         * \param[in] path path of the JSON file.
         * \return the content of the file.
         * \throw std::runtime_error if the file cannot be read, if it is not valid JSON, or if it has an unknown section.
         */
        Json::Value readFile(const std::string& path) const;

        /**
         * \brief Build a component with the factory of its type, and store it in the data.
         *
         * \param[in] parameters the settings, with the type of the component.
         * \param[in,out] data the data receiving the component.
         * \throw std::runtime_error if the type is unknown or registered in several factories, if a setting is missing, unknown or wrong,
         * or if a data has its name.
         */
        void buildComponent(JsonParameters& parameters, Evolution::EvolutionData& data) const;

        /**
         * \brief Set the name, the period, the initialization and the steps of a module without steps from its settings.
         *
         * \param[in] parameters the settings of the module, its type already read.
         * \param[in,out] module the filled module.
         * \throw std::runtime_error if a step cannot be built, or if a setting is unknown or wrong.
         */
        void loadSteps(JsonParameters& parameters, Evolution::Module& module) const;

        /**
         * \brief Build a step with the step factory, called once per step of the file.
         *
         * A step of type "Module" is built here, with the steps it holds (see loadSteps).
         *
         * \param[in] parameters the settings, with the type of the step.
         * \return the step.
         * \throw std::runtime_error if the type is unknown, if a setting is missing, unknown or wrong, or if the builder returns null.
         */
        std::shared_ptr<Evolution::Module> buildStep(JsonParameters& parameters) const;

        /**
         * \brief Create a MetricMapTemplate from its settings: metrics (list of metrics).
         *
         * \param[in] parameters the settings of the template, its name already read.
         * \return the template.
         * \throw std::runtime_error if a metric cannot be built, or if a setting is missing, unknown or wrong.
         */
        std::shared_ptr<Metrics::MetricMapTemplate> createMetricMapTemplate(JsonParameters& parameters) const;

        /**
         * \brief Create a GenotypeGenerator from its settings: representation (name of a representation in the data).
         *
         * \param[in] parameters the settings of the generator, its name already read.
         * \param[in] data the data holding the representation.
         * \return the generator.
         * \throw std::runtime_error if the representation is not in the data, or if a setting is missing, unknown or wrong.
         */
        std::shared_ptr<GraphBased::GenotypeGenerator> createGenotypeGenerator(JsonParameters& parameters, const Evolution::EvolutionData& data) const;

        /**
         * \brief Check that no data has the name of a new component.
         *
         * \param[in] name name of the component.
         * \param[in] data the data receiving the component.
         * \param[in] parameters the settings of the component, for the location of the error.
         * \throw std::runtime_error if a data has the name.
         */
        void checkNameIsFree(const std::string& name, const Evolution::EvolutionData& data, const JsonParameters& parameters) const;
    };

}; // namespace File

#endif // FILE_EVOLUTION_LOADER_H
