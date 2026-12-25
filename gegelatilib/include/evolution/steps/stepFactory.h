#ifndef EVOLUTION_STEP_FACTORY_H
#define EVOLUTION_STEP_FACTORY_H

#include <memory>

#include "evaluation/problem.h"
#include "evolution/module.h"
#include "evolution/steps/logColumnFactory.h"
#include "evolution/steps/logModule.h"
#include "file/factory.h"
#include "metrics/metricFactory.h"

namespace Evolution {

    /**
     * \brief Build the steps of an evolution file (see File::EvolutionLoader).
     *
     * Every step accepts an optional "period" (see Module::setPeriod). Almost every setting is optional: by default, the steps exchange the data of
     * BasicEvolutionConfig (Population, Parents, Offspring, Candidates...), the sizes are 100, and a component is the only one of its kind in the
     * data of the module. Default types, with the parameters of their constructors:
     * - Module: name = "Steps". Its initialization, its steps and its finalization (lists of steps, optional) are built by File::EvolutionLoader.
     * - CreateGenerator, InitPopulation, Evaluate (mode: TRAINING by default, VALIDATION or TESTING), AssignFitness, Select, Reproduce, Mutate,
     *   ConcatIndividuals (lists: list of names, unique = false),
     *   InitialEvaluation (an Evaluate of the Population), ParentSelection (a Select of the Parents in the Population), SurvivorSelection (a Select
     *   of the next Population in the Candidates),
     *   UpdatePotentialNodes (before a Mutate with a NodeTransferMutation), UpdateLineage, TestBest.
     * - TPG steps: UpdateGenerator (memberGenerator: optional, the name of a generator in the data of the module), ProtectAggregated, UpdateArchive (inputMetric: the metric of the inputs, built to get its hash),
     *   CreateArchive (representation: the name of the representation whose inputs are archived, in the data of the module).
     * - Export: individuals, path (without extension), oneFilePerGeneration = false, bestFitness (optional: only the best individual).
     * - GenerateCode: individuals, path (folder of the C code), bestFitness (optional: only the best individual).
     * - Log: name = "Log", output (optional: path of a file, overwritten, the console if not given), separator = "" (e.g. "," or ";" for a
     *   CSV, empty to align the values in columns), columnWidth = 14, columns (list of columns, see LogColumnFactory).
     * - BasicLog: a Log (same settings, columns excepted) with the columns of the log of BasicLogConfig, with its settings.
     *   With stepTimes = false, true to add the duration of each step of the module holding the log before T_Gen (a StepTimes column).
     */
    class StepFactory : public File::Factory<Module> {
      public:
        /**
         * \brief Constructor, with the default types (see registerDefaultTypes).
         *
         * \param[in] metrics the factory building the metrics read by the steps (e.g. the inputs of UpdateArchive). It must outlive this factory.
         * \param[in] logColumns the factory building the columns of the logs. It must outlive this factory.
         */
        StepFactory(const Metrics::MetricFactory& metrics, const LogColumnFactory& logColumns)
            : Factory("step"), metrics{metrics}, logColumns{logColumns}
        {
            this->registerDefaultTypes();
        }

        /**
         * \brief Build a step with the builder of its type, then set its period if given.
         *
         * \param[in] parameters the settings, with the type of the step and its optional period.
         * \return the step.
         * \throw std::runtime_error if the type is unknown, if a setting is missing, unknown or wrong, or if the builder returns null.
         */
        std::unique_ptr<Module> build(File::Parameters& parameters) const override;

      private:
        /// The factory building the metrics read by the steps.
        const Metrics::MetricFactory& metrics;

        /// The factory building the columns of the logs.
        const LogColumnFactory& logColumns;

        /// Add the default types to the factory.
        void registerDefaultTypes();

        /**
         * \brief Create a log, without columns, from the settings shared by Log and BasicLog: output, separator, columnWidth and name.
         *
         * \param[in] parameters the settings of the log.
         * \return the log, written to the file given by output, or to the console.
         * \throw std::runtime_error if a setting is wrong, or if the file cannot be opened.
         */
        std::unique_ptr<LogModule> createLog(File::Parameters& parameters) const;

        /// Read the evaluation mode of an Evaluate step: TRAINING (default), VALIDATION or TESTING.
        static Evaluation::Mode readMode(File::Parameters& parameters);
    };

}; // namespace Evolution

#endif // EVOLUTION_STEP_FACTORY_H
