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

#ifndef EVALUATIONS_PROBLEM_H
#define EVALUATIONS_PROBLEM_H

#include <map>
#include <queue>
#include <inttypes.h>
#include <queue>

#include "rng/rng.h"
#include "metrics/metricMap.h"
#include "individual.h"
#include "util/named.h"

namespace Evaluation {

    /// @brief Mode of an evaluation: the data (or the conditions) used by the problem.
    enum class Mode
    {
        TRAINING,
        VALIDATION,
        TESTING
    };

    /**
     * \brief Name of a mode, to print it: "training", "validation" or "testing".
     *
     * \param[in] mode the mode.
     */
    std::string modeName(Mode mode);
    /**
     * \brief Base class of the problems in which the individuals are evaluated (e.g. a prediction on a dataset, or a reinforcement environment).
     */
    class Problem : public Util::Named
    {
      protected:
      
        /// Input dimensions
        std::vector<Dimensions::Requirement> inputDimensions;

        /// Output dimension
        Dimensions::Requirement outputDimension;

        /// Unique seed of the problem
        uint64_t problemSeed;

      public:
        /**
         * \brief Constructor for Problem.
         * 
         * \param[in] inputDimensions the dimensions of the input sources.
         * \param[in] outputDimension the dimensions of the output source.
         * \param[in] problemSeed unique seed of the problem.
         * \param[in] name name of the problem, used to print and identify it (see Util::Named).
         */
        Problem(const std::vector<Dimensions::Requirement>& inputDimensions, const Dimensions::Requirement& outputDimension, uint64_t problemSeed = 0,
                std::string name = "Problem") : Util::Named(std::move(name)), inputDimensions(inputDimensions), outputDimension(outputDimension), problemSeed(problemSeed)  {};

        /// Default destructor for polymorphism
        virtual ~Problem() = default;

        /**
         * \brief Get a copy of the Problem.
         *
         * Default implementation returns a null pointer.
         *
         * \return a copy of the Problem if it is copyable,
         * otherwise this method returns a NULL pointer.
         */
        virtual std::unique_ptr<Problem> cloneUniquePtr() const;

        /**
         * \brief Can the Problem be copy constructed to evaluate
         * several individuals in parallel.
         *
         * \return true if the Problem can be copied and run in
         * parallel. Default implementation returns false.
         */
        virtual bool isCopyable() const;

        /**
         * \brief get the input dimensions of the problem.
         */
        virtual const std::vector<Dimensions::Requirement>& getInputDimensions() const;

        /**
         * \brief get the output dimension of the problem.
         */
        virtual const Dimensions::Requirement& getOutputDimension() const;

        /**
         * \brief return string of dimension summary
         */
        virtual std::string summary() const;
        
        /**
         * \brief return the unique seed of the problem.
         */
        uint64_t getProblemSeed() const;    

        /**
         * \brief Return the default metric representing the fitness of an evaluation performed on the problem.
         */
        virtual std::unique_ptr<Metrics::Metric> getDefaultFitnessMetric() const = 0;

        /**
         * \brief Compute the hashes identifying the evaluations of an individual, one per iteration.
         */
        virtual std::set<uint64_t> computeEvaluationHashes(
            uint64_t nbIterations, uint64_t generationNumber, Mode mode,
            uint64_t problemSeed) const;

        /**
         * \brief Evaluate an individual and store the requested metrics.
         *
         * Must be implemented by each problem: it executes the individual on the evaluations
         * identified by the hashes, and extracts the metrics from the metric map template.
         *
         * \param[in] individual The individual whose genotype is evaluated.
         * \param[in] metrics list of metrics to extract from the individual.
         * \param[in] hashes list of hash to use to set the seed of the evaluation
         */
        virtual void extractMetrics(
            const Individual& individual, Metrics::MetricMap& metrics,
            const std::set<uint64_t>& hashes) const = 0;

        /**
         * \brief Test an individual on the evaluations of Mode::TESTING, and return its score.
         *
         * Must be implemented by each problem, which defines its score (e.g. the average sum
         * of rewards of the episodes, or the accuracy on the testing data).
         *
         * The individual is evaluated in this problem, not in a copy: do not call
         * test while this problem evaluates other individuals.
         *
         * \param[in] individual the individual to test.
         * \param[in] nbIterations the number of evaluations (see computeEvaluationHashes).
         * \param[in] render whether the evaluations are shown while they run.
         * \return the score of the individual.
         * \throw std::invalid_argument if nbIterations is 0.
         * \throw std::runtime_error if render is true and the problem cannot be rendered.
         */
        virtual double test(const Individual& individual, size_t nbIterations, bool render = false) const = 0;

    };
}; // namespace Evaluation

#endif
