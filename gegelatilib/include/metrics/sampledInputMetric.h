#ifndef SAMPLED_INPUT_METRIC_H
#define SAMPLED_INPUT_METRIC_H

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "metrics/inputMetric.h"
#include "rng/rng.h"

namespace Metrics {

    /**
     * @brief InputMetric that records only a sample of the inputs, to bound the memory used.
     *
     * Before each execution step, the inputs are recorded with a given probability, in a queue of a maximum size: when
     * it is full, the oldest inputs are removed. The random draws are seeded with the hash of the evaluation, so an
     * evaluation always records the same inputs.
     *
     * It has the hash of InputMetric (see hash), so it is read as an InputMetric, and it replaces it in a metric template.
     */
    class SampledInputMetric : public InputMetric
    {
    protected:
        /// @brief Probability to record the inputs of a step, in ]0, 1].
        const double probability;

        /// @brief Maximum number of recorded inputs, zero for no maximum.
        const size_t maxInputs;

        /// @brief Random generator of the draws, seeded with the hash of the evaluation at its first step.
        RNG::RNG rng;

        /// @brief Indicates if the random generator is seeded.
        bool isSeeded = false;

    public:
        /**
         * @brief Constructor.
         * @param probability Probability to record the inputs of a step, in ]0, 1].
         * @param maxInputs Maximum number of recorded inputs, zero for no maximum.
         * @throw std::invalid_argument if the probability is not in ]0, 1].
         */
        SampledInputMetric(double probability, size_t maxInputs) : probability{probability}, maxInputs{maxInputs}
        {
            if(!(probability > 0.0 && probability <= 1.0)) {
                throw std::invalid_argument("Metrics::SampledInputMetric: the probability must be in ]0, 1], received " + std::to_string(probability));
            }
        }

        /// @brief Creates an empty instance of this metric, with the same probability and maximum.
        std::unique_ptr<Metric> cloneEmptyPtr() const override;

        /**
         * @brief Records the inputs provided before an execution step, with the probability, in the queue.
         * @param hash Unique hash identifying the evaluation, which seeds the draws at the first step.
         * @param individual Individual performing the step.
         * @param inputs Inputs provided to the execution step.
         * @param problem Problem in which the individual is evaluated.
         */
        void extractBeforeExecution(const uint64_t& hash, const Individual& individual, const std::vector<Data::DataValue>& inputs, const Evaluation::Problem& problem) override;

        /// @brief Returns the hash of InputMetric, so this metric is read as an InputMetric.
        uint64_t hash() const noexcept override;

        /// @brief Returns the probability to record the inputs of a step.
        double getProbability() const;

        /// @brief Returns the maximum number of recorded inputs, zero for no maximum.
        size_t getMaxInputs() const;
    };

} // namespace Metrics

#endif // SAMPLED_INPUT_METRIC_H
