#ifndef EVOLUTION_TEST_BEST_STEP_H
#define EVOLUTION_TEST_BEST_STEP_H

#include <string>
#include <utility>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step testing the best individual of a list on a problem, and storing its score (see Evaluation::Problem::test).
     *
     * The score is stored as a double. With render, the problem shows the test while it runs (e.g. the environment of a
     * ReinforcementProblem after each action). Nothing is tested when no individual of the list has a fitness.
     */
    class TestBestStep : public Module {
        protected:
            /// Name of the individuals among which the best one is tested.
            std::string individuals;

            /// Name of the fitness ranking the individuals.
            std::string fitness;

            /// Name of the problem in which the best individual is tested.
            std::string problem;

            /// Number of evaluations of the test.
            size_t nbIterations;

            /// Indicates if the test is shown while it runs.
            bool render;

            /// Name of the score of the best individual.
            std::string score;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] individuals name of the individuals among which the best one is tested, a list of individuals.
             * \param[in] fitness name of the fitness ranking the individuals.
             * \param[in] problem name of the problem in which the best individual is tested, stored in the data as an Evaluation::Problem.
             * \param[in] nbIterations number of evaluations of the test (e.g. episodes, or testing samples).
             * \param[in] render indicates if the test is shown while it runs.
             * \param[in] score name of the score of the best individual, a double.
             * \param[in] name name of the step.
             */
            TestBestStep(std::string individuals, std::string fitness, std::string problem, size_t nbIterations, bool render,
                         std::string score, std::string name = "TestBest")
                : Module(std::move(name)), individuals{std::move(individuals)}, fitness{std::move(fitness)}, problem{std::move(problem)},
                  nbIterations{nbIterations}, render{render}, score{std::move(score)}
            {
                this->require(this->individuals);
                this->require(this->fitness);
                this->require(this->problem);
                this->provide(this->score);
            }

            /// Inherited from Module
            virtual std::string details() const override;
            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the individuals among which the best one is tested.
            const std::string& getIndividuals() const { return this->individuals; }

            /// Return the name of the fitness ranking the individuals.
            const std::string& getFitness() const { return this->fitness; }

            /// Return the name of the problem in which the best individual is tested.
            const std::string& getProblem() const { return this->problem; }

            /// Return the number of evaluations of the test.
            size_t getNbIterations() const { return this->nbIterations; }

            /// Return true if the test is shown while it runs.
            bool isRendered() const { return this->render; }

            /// Return the name of the score of the best individual.
            const std::string& getScore() const { return this->score; }
    };

}; // namespace Evolution

#endif // EVOLUTION_TEST_BEST_STEP_H
