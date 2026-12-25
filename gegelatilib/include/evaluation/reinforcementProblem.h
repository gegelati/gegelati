/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019 - 2022)
 * Nicolas Sourbier <nsourbie@insa-rennes.fr> (2019 - 2020)
 * Pierre-Yves Le Rolland-Raumer <plerolla@insa-rennes.fr> (2020)
 * Quentin Vacher <qvacher@insa-rennes.fr> (2023 - 2025)
 *
 * GEGELATI is an open-source reinforcement learning framework for training
 * artificial intelligence based on Tangled Program Graphs (TPGs).
 *
 * This software is governed by the CeCILL-C license under French law and
 * abiding by the rules of distribution of free software. You can use,
 * modify and/ or redistribute the software under the terms of the CeCILL-C
 * license as circulated by CEA, CNRS and INRIA at the following URL
 * "http://www.cecill.info".
 *
 * As a counterpart to the access to the source code and rights to copy,
 * modify and redistribute granted by the license, users are provided only
 * with a limited warranty and the software's author, the holder of the
 * economic rights, and the successive licensors have only limited
 * liability.
 *
 * In this respect, the user's attention is drawn to the risks associated
 * with loading, using, modifying and/or developing or reproducing the
 * software by the user in light of its specific status of free software,
 * that may mean that it is complicated to manipulate, and that also
 * therefore means that it is reserved for developers and experienced
 * professionals having in-depth computer knowledge. Users are therefore
 * encouraged to load and test the software's suitability as regards their
 * requirements in conditions enabling the security of their systems and/or
 * data to be ensured and, more generally, to use and operate it in the
 * same conditions as regards security.
 *
 * The fact that you are presently reading this means that you have had
 * knowledge of the CeCILL-C license and that you accept its terms.
 */

#ifndef REINFORCEMENT_PROBLEM_H
#define REINFORCEMENT_PROBLEM_H

#include "evaluation/problem.h"
#include "evaluation/reinforcementEnvironment.h"


namespace Evaluation {

    /**
     * \brief Problem in which the individuals act in a reinforcement environment, one episode per evaluation.
     */
    class ReinforcementProblem : public Problem
    {
      protected:
        /// Environment in which the individuals act.
        std::shared_ptr<Evaluation::ReinforcementEnvironment> env;

      public:
        /**
         * \brief Constructor for ReinforcementProblem.
         * 
         * \param[in] env the reinforcement environment in which the individuals are evaluated.
         * \param[in] problemSeed the seed of the problem.
         * \param[in] name name of the problem, used to print and identify it (see Util::Named), e.g. the name of the game.
         */
        ReinforcementProblem(
            const std::shared_ptr<Evaluation::ReinforcementEnvironment>& env, uint64_t problemSeed = 0, std::string name = "ReinforcementProblem")
            : Problem(env->getInputDimensions(), env->getOutputDimension(), problemSeed, std::move(name)), env{env} {};


        /// Default destructor for polymorphism
        virtual ~ReinforcementProblem() = default;


        /**
         * \brief Return a copy of the problem with a copy of its environment, throw std::runtime_error if the environment cannot be copied.
         */
        virtual std::unique_ptr<Problem> cloneUniquePtr() const override;

        /**
         * \brief Reinforcement problem is copyable if the environment is
         */
        virtual bool isCopyable() const override;


        /**
         * \brief Return a RewardMetric: the default metric representing the fitness of an evaluation performed an Reinforcement Problem.
         */
        virtual std::unique_ptr<Metrics::Metric> getDefaultFitnessMetric() const override;

        /**
         * \brief Evaluate the individual with one episode per hash.
         *
         * Each episode resets the environment with the hash as seed, then lets the individual
         * act until the environment is terminal or its maximum number of steps is reached.
         */
        virtual void extractMetrics(
            const Individual& individual, Metrics::MetricMap& metrics,
            const std::set<uint64_t>& hashes) const override;

        /**
         * \brief Test the individual on testing episodes, and return its average sum of rewards.
         *
         * The episodes are played as in extractMetrics. With render, the environment is
         * rendered after the reset and after each action (see ReinforcementEnvironment::render).
         *
         * \throw std::invalid_argument if nbIterations is 0.
         * \throw std::runtime_error if render is true and the environment cannot be rendered.
         */
        virtual double test(const Individual& individual, size_t nbIterations, bool render = false) const override;

        /**
         * \brief return a const reference of the rl environment.
         */
        virtual const Evaluation::ReinforcementEnvironment& getEnvironment() const;
    };
}; // namespace Evaluation

#endif
