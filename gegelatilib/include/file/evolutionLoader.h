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
     * The components of the file are stored in the data of the module, and the module of the file is added to its steps.
     * Lambda steps are added to the loaded module (see Evolution::Module::insertAfter).
     *
     * \code
     * std::shared_ptr<Evolution::Module> root = std::make_shared<Evolution::Module>("Experiment");
     * root->getData().set<Evaluation::Problem>("Problem", problem);
     * root->getData().set<const Representations::Representation>("LGP", representation);
     *
     * File::EvolutionLoader loader;
     * loader.loadComponents("components.json", *root);
     * std::shared_ptr<Evolution::Module> evolution = loader.loadModule("evolution.json", *root);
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
         * \brief Build the components of a file and store them in the data of a module.
         *
         * The section "module" of the file, if any, is ignored. Nothing is stored if the file cannot be loaded.
         *
         * \param[in] path path of the JSON file.
         * \param[in,out] module the module receiving the components.
         * \throw std::runtime_error if the file cannot be read, if it is not valid JSON, if it has no section "components", if an object
         * of the file is wrong (unknown type, missing, unknown or wrong setting), or if a component has the name of a data of the module.
         * The error gives the path of the file and the location of the object, e.g. "components[3]".
         */
        void loadComponents(const std::string& path, Evolution::Module& module) const;

        /**
         * \brief Build the module of a file and add it to the steps of a module.
         *
         * The section "components" of the file, if any, is ignored. Nothing is added if the file cannot be loaded.
         * The data required by the steps are checked when the module evolves (see Evolution::Module::evolve).
         *
         * \param[in] path path of the JSON file.
         * \param[in,out] module the module receiving the module of the file, whose data hold the components.
         * \return the module of the file, e.g. to add lambda steps.
         * \throw std::runtime_error if the file cannot be read, if it is not valid JSON, if it has no section "module", if an object
         * of the file is wrong (unknown type, missing, unknown or wrong setting), or if the module already has a step with the name of the
         * module of the file. The error gives the path of the file and the location of the object, e.g. "module.steps[3]".
         */
        std::shared_ptr<Evolution::Module> loadModule(const std::string& path, Evolution::Module& module) const;

        /**
         * \brief Load the components of a file, if it has some, then its module into a module, see loadComponents and loadModule.
         *
         * Nothing is stored or added if the file cannot be loaded.
         *
         * \param[in] path path of the JSON file.
         * \param[in,out] module the module receiving the components and the module of the file.
         * \return the module of the file.
         * \throw std::runtime_error if the file cannot be loaded, see loadComponents and loadModule.
         */
        std::shared_ptr<Evolution::Module> load(const std::string& path, Evolution::Module& module) const;

      private:
        /**
         * \brief Load the sections of a file into a module, see load.
         *
         * \param[in] path path of the JSON file.
         * \param[in,out] module the module receiving the sections.
         * \param[in] readComponents indicates if the section "components" is loaded (required if the module is not read), ignored otherwise.
         * \param[in] readModule indicates if the section "module" is loaded, ignored otherwise.
         * \return the module of the file, null if not read.
         */
        std::shared_ptr<Evolution::Module> loadFile(const std::string& path, Evolution::Module& module, bool readComponents, bool readModule) const;

        /**
         * \brief Build a component with the factory of its type, and store it in the components.
         *
         * \param[in] parameters the settings, with the type of the component.
         * \param[in,out] components the data with the components already built, receiving the new one.
         * \throw std::runtime_error if the type is unknown or registered in several factories, if a setting is missing, unknown or wrong,
         * or if a data has its name.
         */
        void buildComponent(JsonParameters& parameters, Evolution::EvolutionData& components) const;

        /**
         * \brief Build a step with the step factory, called once per step of the file.
         *
         * A step of type "Module" is built empty by the factory, then its initialization and its steps are built here, one by one.
         *
         * \param[in] parameters the settings, with the type of the step.
         * \return the step.
         * \throw std::runtime_error if the type is unknown, if a setting is missing, unknown or wrong, or if the builder returns null.
         */
        std::shared_ptr<Evolution::Module> buildStep(JsonParameters& parameters) const;

        /**
         * \brief Build a list of steps and add them to a module.
         *
         * \param[in] stepList the settings of the steps.
         * \param[in,out] module the module receiving the steps (e.g. the initialization of a module).
         * \throw std::runtime_error if a step cannot be built.
         */
        void buildSteps(std::vector<JsonParameters>& stepList, Evolution::Module& module) const;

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
         * \param[in] components the data with the components already built.
         * \return the generator.
         * \throw std::runtime_error if the representation is not in the data, or if a setting is missing, unknown or wrong.
         */
        std::shared_ptr<GraphBased::GenotypeGenerator> createGenotypeGenerator(JsonParameters& parameters, const Evolution::EvolutionData& components) const;

        /**
         * \brief Check that no data has the name of a new component.
         *
         * \param[in] name name of the component.
         * \param[in] components the data with the components already built.
         * \param[in] parameters the settings of the component, for the location of the error.
         * \throw std::runtime_error if a data has the name.
         */
        void checkNameIsFree(const std::string& name, const Evolution::EvolutionData& components, const JsonParameters& parameters) const;
    };

}; // namespace File

#endif // FILE_EVOLUTION_LOADER_H
