#ifndef EVOLUTION_LOG_COLUMN_FACTORY_H
#define EVOLUTION_LOG_COLUMN_FACTORY_H

#include "evolution/steps/logColumnStep.h"
#include "file/factory.h"

namespace Evolution {

    /**
     * \brief Build the columns of the log of an evolution file, listed by a step of type "Log" (see File::EvolutionLoader).
     *
     * Each column has an optional name, its header, and an optional precision (digits after the decimal point), with the defaults of
     * BasicLogConfig and OriginTPGEvolutionConfig. Default types:
     * - Generation ("Gen"), GenerationTime ("T_Gen"), TotalTime ("T_Total").
     * - PopulationSize (population, "Pop_Size").
     * - MinFitness, AvgFitness, MaxFitness (population, fitness, "Fit_Min", "Fit_Avg", "Fit_Max"): e.g. named "Val_Min" for a validation fitness.
     * - TestScore (score, "Test").
     * - NbVertices (roots, "NbVertex"), NbMembers (roots, memberRepresentation, "NbMember"): the graphs of a TPG population.
     * - StepTime (step, named by the step, precision 4): the duration of a step of the module holding the log.
     * - StepTimes (precision 4): one StepTime column per step of the module holding the log, at its position.
     *
     * Each type builds a column class, e.g. MinFitness a MinFitnessColumn (see logColumnStep.h, and tpgSteps.h for the graphs of a TPG population).
     * The StepTime and StepTimes columns get their steps once the whole module is built (see addStepTimes).
     */
    class LogColumnFactory : public File::Factory<LogColumnStep> {
      public:
        /// Constructor, with the default types (see registerDefaultTypes).
        LogColumnFactory() : Factory("log column")
        {
            this->registerDefaultTypes();
        }

        /**
         * \brief Give their steps to the step time columns of the logs of a module, once the module is built.
         *
         * The columns of a log time the steps of the module holding the log: a StepTime column gets the step of its name, a StepTimes
         * column is replaced by one StepTime column per step. The nested modules, the initializations and the
         * finalizations are handled the same way.
         *
         * \param[in,out] module the module.
         * \throw std::runtime_error if a StepTime column times a step that is not in the module holding its log.
         */
        void addStepTimes(Module& module) const;

      private:
        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace Evolution

#endif // EVOLUTION_LOG_COLUMN_FACTORY_H
