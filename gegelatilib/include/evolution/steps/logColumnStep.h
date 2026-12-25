#ifndef EVOLUTION_LOG_COLUMN_STEP_H
#define EVOLUTION_LOG_COLUMN_STEP_H

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step computing one column of a log: a number computed from the data at each generation (see LogModule).
     *
     * The value is computed by computeValue: the function given to the constructor, or the method of a subclass (e.g. MinFitnessColumn).
     * The data read by the column are required by the step, like the data of any step, so the evolution checks that they are provided.
     * The value is not a number, written "-", when the data do not exist yet (e.g. the offspring in the row of the initial state), when the
     * computation returns NaN (e.g. a fitness not computed during the generation), or when the step did not run during the generation (see setPeriod).
     */
    class LogColumnStep : public Module {
        protected:
            /// Function computing the value of the column from the data, NaN if there is none. Empty for a subclass overriding computeValue.
            std::function<double(const EvolutionData&)> value;

            /// Number of digits after the decimal point, zero for counts.
            int precision;

            /// Value computed by the last run of the step.
            double lastValue = 0.0;

            /// Generation of the last run of the step, to tell whether the value is the one of the current generation.
            uint64_t lastGeneration = 0;

            /// Indicates if the step ran at least once.
            bool hasRun = false;

            /**
             * \brief Constructor of a subclass computing the value by overriding computeValue.
             *
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point, zero for counts.
             * \param[in] required names of the data read by computeValue.
             */
            LogColumnStep(std::string name, int precision, const std::set<std::string>& required = {})
                : Module(std::move(name)), precision{precision}
            {
                for(const std::string& data: required) {
                    this->require(data);
                }
            }

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] name heading of the column.
             * \param[in] value function computing the value of the column from the data, NaN if there is none.
             * \param[in] precision number of digits after the decimal point, zero for counts.
             * \param[in] required names of the data read by the function.
             */
            LogColumnStep(std::string name, std::function<double(const EvolutionData&)> value, int precision = 2, std::set<std::string> required = {})
                : Module(std::move(name)), value{std::move(value)}, precision{precision}
            {
                for(const std::string& data: required) {
                    this->require(data);
                }
            }

            /**
             * \brief Text of a value with a given number of digits after the decimal point, "-" if it is not a number.
             *
             * \param[in] value the value.
             * \param[in] precision number of digits after the decimal point.
             */
            static std::string format(double value, int precision);

            /**
             * \brief Return the text of the value of the column for the current generation, "-" if there is none.
             *
             * \param[in] data the data of the evolution.
             */
            std::string text(const EvolutionData& data) const;

            /**
             * \brief Compute the value of the column from the data, called when the required data exist.
             *
             * \param[in] data the data of the evolution.
             * \return the value, NaN if there is none. By default, the value of the function given to the constructor.
             */
            virtual double computeValue(const EvolutionData& data);

            /// Inherited from Module, computes the value of the column.
            virtual void apply(EvolutionData& data) override;

            /// Return the number of digits after the decimal point, zero for counts.
            int getPrecision() const { return this->precision; }
    };

    /// Column of a log showing the current generation.
    class GenerationColumn : public LogColumnStep {
        public:
            /**
             * \brief Constructor.
             *
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit GenerationColumn(std::string name = "Gen", int precision = 0) : LogColumnStep(std::move(name), precision)
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

    /// Column of a log showing the time in seconds of the generation: since the previous row, or since the start of the evolution for the generation 0.
    class GenerationTimeColumn : public LogColumnStep {
        protected:
            /// Time of the evolution at the previous row.
            double previousTime = 0.0;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit GenerationTimeColumn(std::string name = "T_Gen", int precision = 2) : LogColumnStep(std::move(name), precision)
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

    /// Column of a log showing the time in seconds since the start of the evolution (see EvolutionData::stopwatch).
    class TotalTimeColumn : public LogColumnStep {
        public:
            /**
             * \brief Constructor.
             *
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit TotalTimeColumn(std::string name = "T_Total", int precision = 2) : LogColumnStep(std::move(name), precision)
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

    /// Column of a log showing the number of individuals of a population.
    class PopulationSizeColumn : public LogColumnStep {
        protected:
            /// Name of the individuals of the population.
            std::string population;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] population name of the individuals of the population.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit PopulationSizeColumn(std::string population, std::string name = "Pop_Size", int precision = 0)
                : LogColumnStep(std::move(name), precision, std::set<std::string>{population}), population{std::move(population)}
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;

            /// Return the name of the individuals of the population.
            const std::string& getPopulation() const { return this->population; }
    };

    /// Base of the columns of a log showing a statistic of the fitness of a population, not a number if it was not computed during the generation.
    class FitnessColumn : public LogColumnStep {
        protected:
            /// Name of the individuals of the population.
            std::string population;

            /// Name of the fitness of the individuals.
            std::string fitness;

            /**
             * \brief Constructor.
             *
             * \param[in] population name of the individuals of the population.
             * \param[in] fitness name of the fitness of the individuals.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            FitnessColumn(std::string population, std::string fitness, std::string name, int precision)
                : LogColumnStep(std::move(name), precision, std::set<std::string>{population, fitness}), population{std::move(population)},
                  fitness{std::move(fitness)}
            {
            }

            /**
             * \brief Return the fitness of the individuals of the population that have one.
             *
             * \param[in] data the data of the evolution.
             * \return the fitness values, empty if the fitness was not computed during the current generation.
             */
            std::vector<double> getFitnessValues(const EvolutionData& data) const;

        public:
            /// Return the name of the individuals of the population.
            const std::string& getPopulation() const { return this->population; }

            /// Return the name of the fitness of the individuals.
            const std::string& getFitness() const { return this->fitness; }
    };

    /// Column of a log showing the minimum fitness of a population.
    class MinFitnessColumn : public FitnessColumn {
        public:
            /**
             * \brief Constructor.
             *
             * \param[in] population name of the individuals of the population.
             * \param[in] fitness name of the fitness of the individuals.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            MinFitnessColumn(std::string population, std::string fitness, std::string name = "Fit_Min", int precision = 2)
                : FitnessColumn(std::move(population), std::move(fitness), std::move(name), precision)
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

    /// Column of a log showing the average fitness of a population.
    class AvgFitnessColumn : public FitnessColumn {
        public:
            /**
             * \brief Constructor.
             *
             * \param[in] population name of the individuals of the population.
             * \param[in] fitness name of the fitness of the individuals.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            AvgFitnessColumn(std::string population, std::string fitness, std::string name = "Fit_Avg", int precision = 2)
                : FitnessColumn(std::move(population), std::move(fitness), std::move(name), precision)
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

    /// Column of a log showing the maximum fitness of a population.
    class MaxFitnessColumn : public FitnessColumn {
        public:
            /**
             * \brief Constructor.
             *
             * \param[in] population name of the individuals of the population.
             * \param[in] fitness name of the fitness of the individuals.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            MaxFitnessColumn(std::string population, std::string fitness, std::string name = "Fit_Max", int precision = 2)
                : FitnessColumn(std::move(population), std::move(fitness), std::move(name), precision)
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

    /// Column of a log showing the test score of the best individual (see TestBestStep), not a number if it was not tested during the generation.
    class TestScoreColumn : public LogColumnStep {
        protected:
            /// Name of the test score.
            std::string score;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] score name of the test score.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit TestScoreColumn(std::string score, std::string name = "Test", int precision = 2)
                : LogColumnStep(std::move(name), precision, std::set<std::string>{score}), score{std::move(score)}
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;

            /// Return the name of the test score.
            const std::string& getScore() const { return this->score; }
    };

    /**
     * \brief Column of a log showing the duration in seconds of the last run of a step (see Module::getLastDuration), not a number if the
     * step does not exist anymore.
     *
     * The step is held weakly, so that a log timing the module holding it does not keep it alive (see BasicLogConfig::addStepTimeColumns).
     * A column of an evolution file is built with the name of the step only, and gets the step once the module is built (see
     * LogColumnFactory::addStepTimes).
     */
    class StepTimeColumn : public LogColumnStep {
        protected:
            /// Name of the timed step, empty for all the steps of the module holding the log.
            std::string step;

            /// The timed step.
            std::weak_ptr<const Module> timed;

        public:
            /**
             * \brief Constructor, timing a step.
             *
             * \param[in] step the timed step, which names the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit StepTimeColumn(const std::shared_ptr<const Module>& step, int precision = 4) : StepTimeColumn(step->name(), step, precision)
            {
            }

            /**
             * \brief Constructor, timing a step.
             *
             * \param[in] name heading of the column.
             * \param[in] step the timed step.
             * \param[in] precision number of digits after the decimal point.
             */
            StepTimeColumn(std::string name, const std::shared_ptr<const Module>& step, int precision = 4)
                : LogColumnStep(std::move(name), precision), step{step->name()}, timed{step}
            {
            }

            /**
             * \brief Constructor, with the name of the timed step only, the step being given later (see setTimed).
             *
             * \param[in] name heading of the column.
             * \param[in] step name of the timed step, empty for all the steps of the module holding the log.
             * \param[in] precision number of digits after the decimal point.
             */
            StepTimeColumn(std::string name, std::string step, int precision = 4) : LogColumnStep(std::move(name), precision), step{std::move(step)}
            {
            }

            /// Return the name of the timed step, empty for all the steps of the module holding the log.
            const std::string& getStep() const { return this->step; }

            /// Return the timed step, null if not given yet or if it does not exist anymore.
            std::shared_ptr<const Module> getTimed() const { return this->timed.lock(); }

            /**
             * \brief Set the timed step.
             *
             * \param[in] timed the step.
             */
            void setTimed(const std::shared_ptr<const Module>& timed) { this->timed = timed; }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;
    };

}; // namespace Evolution

#endif // EVOLUTION_LOG_COLUMN_STEP_H
