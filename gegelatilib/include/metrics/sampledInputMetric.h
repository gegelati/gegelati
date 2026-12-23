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
     * it is full, the oldest inputs are removed. The random draws are seeded with the hash of the evaluation, the ID of the individual
     * and the seed of the metric: the evaluation of an individual always records the same inputs, while two individuals evaluated on the
     * same inputs, or two metrics with different seeds, record different ones.
     *
     * Its hash combines its class with its settings (see hash): two sampled metrics with the same settings and seed record the same inputs
     * of an individual, so a template keeps only one of them, while different settings or seeds are all measured. Its readers find it with its hash, and read
     * it as an InputMetric, the class it derives from.
     */
    class SampledInputMetric : public InputMetric
    {
    protected:
        /// @brief Probability to record the inputs of a step, in ]0, 1].
        const double probability;

        /// @brief Maximum number of recorded inputs, zero for no maximum.
        const size_t maxInputs;

        /// @brief Seed of the draws, mixed with the hash of the evaluation and the ID of the individual.
        const uint64_t seed;

        /// @brief Random generator of the draws, seeded with the hash of the evaluation, the ID of the individual and the seed at the first step.
        RNG::RNG rng;

        /// @brief Indicates if the random generator is seeded.
        bool isSeeded = false;

    public:
        /**
         * @brief Constructor.
         * @param probability Probability to record the inputs of a step, in ]0, 1].
         * @param maxInputs Maximum number of recorded inputs, zero for no maximum.
         * @param seed Seed of the draws, mixed with the hash of the evaluation and the ID of the individual: give another seed to measure other inputs with the same settings.
         * @throw std::invalid_argument if the probability is not in ]0, 1].
         */
        SampledInputMetric(double probability, size_t maxInputs, uint64_t seed = 0) : probability{probability}, maxInputs{maxInputs}, seed{seed}
        {
            if(!(probability > 0.0 && probability <= 1.0)) {
                throw std::invalid_argument("Metrics::SampledInputMetric: the probability must be in ]0, 1], received " + std::to_string(probability));
            }
        }

        /// @brief Creates an empty instance of this metric, with the same probability, maximum and seed.
        std::unique_ptr<Metric> cloneEmptyPtr() const override;

        /**
         * @brief Records the inputs provided before an execution step, with the probability, in the queue.
         * @param hash Unique hash identifying the evaluation, which seeds the draws at the first step with the individual and the seed of the metric.
         * @param individual Individual performing the step, its ID seeds the draws at the first step.
         * @param inputs Inputs provided to the execution step.
         * @param problem Problem in which the individual is evaluated.
         */
        void extractBeforeExecution(const uint64_t& hash, const Individual& individual, const std::vector<Data::DataValue>& inputs, const Evaluation::Problem& problem) override;

        /**
         * @brief Returns the hash of the class combined with the probability, the maximum and the seed.
         *
         * With a probability of 1, nothing is drawn: the seed changes nothing and is not in the hash. With a probability of 1 and no
         * maximum, every input is recorded: it is the hash of InputMetric, as the metrics are the same.
         */
        uint64_t hash() const noexcept override;

        /// @brief Returns the probability to record the inputs of a step.
        double getProbability() const;

        /// @brief Returns the maximum number of recorded inputs, zero for no maximum.
        size_t getMaxInputs() const;

        /// @brief Returns the seed of the draws.
        uint64_t getSeed() const;
    };

} // namespace Metrics

#endif // SAMPLED_INPUT_METRIC_H
