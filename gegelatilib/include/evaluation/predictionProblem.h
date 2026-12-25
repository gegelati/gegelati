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

#ifndef PREDICTION_PROBLEM_H
#define PREDICTION_PROBLEM_H

#include <map>
#include <memory>

#include "evaluation/dataset.h"
#include "evaluation/problem.h"

namespace Evaluation {

    /**
     * \brief Problem in which the individuals predict the outputs of the samples of datasets (e.g. a classification).
     *
     * There is one dataset for the training, and optionally one for the validation and one for the testing.
     *
     * The hash of an evaluation is the number of a sample. The samples are numbered across the datasets: the training samples first,
     * then the validation samples, then the testing samples. Use getInputsAt and getOutputAt to get the sample of a hash.
     */
    class PredictionProblem : public Problem
    {
      protected:
        /// Dataset of each mode, without the modes that have none.
        std::map<Mode, std::shared_ptr<const DataSet>> dataSets;

      public:
        /**
         * \brief Constructor for PredictionProblem.
         *
         * \param[in] trainingData the samples of the training, required.
         * \param[in] validationData the samples of the validation, null for none.
         * \param[in] testingData the samples of the testing, null for none.
         * \param[in] problemSeed the seed of the problem.
         * \param[in] name name of the problem, used to print and identify it (see Util::Named), e.g. the name of the dataset.
         * \throw std::runtime_error if the datasets do not have the same dimensions.
         */
        PredictionProblem(std::shared_ptr<const DataSet> trainingData, std::shared_ptr<const DataSet> validationData = nullptr,
                          std::shared_ptr<const DataSet> testingData = nullptr, uint64_t problemSeed = 0, std::string name = "PredictionProblem");

        /// Inherited from Named, adds the number of samples of the datasets.
        virtual std::string getDetails() const override;

        /// Default destructor for polymorphism
        virtual ~PredictionProblem() = default;

        /**
         * \brief Return a copy of the problem, sharing the same datasets as they are constant.
         */
        virtual std::unique_ptr<Problem> cloneUniquePtr() const override;

        /**
         * \brief PredictionProblem is always copyable.
         */
        virtual bool isCopyable() const override;


        /**
         * \brief Return a PredictionMetric: the default metric representing the fitness of an evaluation performed an Prediction Problem.
         */
        virtual std::unique_ptr<Metrics::Metric> getDefaultFitnessMetric() const override;

        /**
         * \brief Compute the hashes of the evaluations: the numbers of the samples drawn in the dataset of the mode.
         *
         * A sample is never drawn twice. All the samples are used if there are fewer than the number of iterations.
         *
         * \throw std::runtime_error if the mode has no data.
         */
        virtual std::set<uint64_t> computeEvaluationHashes(
            uint64_t nbIterations, uint64_t generationNumber, Mode mode,
            uint64_t problemSeed) const override;

        /**
         * \brief Return the inputs of the sample identified by a hash.
         *
         * \param[in] hash the hash, see computeEvaluationHashes.
         * \throw std::runtime_error if there is no such sample.
         */
        virtual const std::vector<Data::DataValue>& getInputsAt(uint64_t hash) const;

        /**
         * \brief Return the expected output of the sample identified by a hash.
         *
         * \param[in] hash the hash, see computeEvaluationHashes.
         * \throw std::runtime_error if there is no such sample.
         */
        virtual const Data::DataValue& getOutputAt(uint64_t hash) const;

        /**
         * \brief Evaluate the individual on the samples identified by the hashes.
         *
         * For each hash, the individual is executed on the corresponding inputs and the metrics
         * are extracted before and after execution, then once for the whole evaluation.
         */
        virtual void extractMetrics(
            const Individual& individual, Metrics::MetricMap& metrics,
            const std::set<uint64_t>& hashes) const override;

        /**
         * \brief Test the individual on testing samples, and return its accuracy.
         *
         * \throw std::invalid_argument if nbIterations is 0.
         * \throw std::runtime_error if render is true (a prediction problem cannot be
         * rendered), or if the problem has no testing data.
         */
        virtual double test(const Individual& individual, size_t nbIterations, bool render = false) const override;
    };
}; // namespace Evaluation

#endif // PREDICTION_PROBLEM_H
