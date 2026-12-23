#include "metrics/sampledInputMetric.h"

#include <typeindex>

#include "individual.h"
#include "util/hash.h"

std::unique_ptr<Metrics::Metric> Metrics::SampledInputMetric::cloneEmptyPtr() const
{
    return std::make_unique<SampledInputMetric>(this->probability, this->maxInputs, this->seed);
}

void Metrics::SampledInputMetric::extractBeforeExecution(const uint64_t& hash, const Individual& individual, const std::vector<Data::DataValue>& inputs, const Evaluation::Problem& problem)
{
    // The draws of an evaluation depend on its hash, on the individual and on the seed. Individuals evaluated on the same inputs (e.g. the
    // samples of a prediction problem) thus record different ones. The seed 0 changes nothing; the other seeds are spread over all the
    // bits (multiplied by the golden ratio), so that two seeds do not give the same draws on nearby hashes.
    if(!this->isSeeded) {
        Util::Hash<uint64_t> hasher;
        this->rng.setSeed(hash ^ hasher(individual.getIndividualID()) ^ (this->seed * 0x9E3779B97F4A7C15ULL));
        this->isSeeded = true;
    }

    // Record the inputs with the probability (always with a probability of 1), then remove the oldest ones if the queue is full.
    if(this->probability < 1.0 && this->rng.getDouble(0.0, 1.0) >= this->probability) {
        return;
    }
    InputMetric::extractBeforeExecution(hash, individual, inputs, problem);
    if(this->maxInputs > 0 && this->inputs.size() > this->maxInputs) {
        this->inputs.erase(this->inputs.begin());
    }
}

uint64_t Metrics::SampledInputMetric::hash() const noexcept
{
    // Recording every input is what an InputMetric does: it is the same metric.
    if(this->probability == 1.0 && this->maxInputs == 0) {
        return InputMetric::staticHash();
    }

    // The draws only depend on the settings, the seed and the evaluation, so metrics with the same settings and seed record the same inputs.
    Util::Hash<uint64_t> hasher;
    uint64_t result = std::type_index(typeid(SampledInputMetric)).hash_code();
    result = hasher(result ^ Util::Hash<double>{}(this->probability));
    result = hasher(result ^ this->maxInputs);
    // With a probability of 1 nothing is drawn, so the seed changes nothing.
    if(this->probability < 1.0) {
        result = hasher(result ^ this->seed);
    }
    return result;
}

double Metrics::SampledInputMetric::getProbability() const
{
    return this->probability;
}

size_t Metrics::SampledInputMetric::getMaxInputs() const
{
    return this->maxInputs;
}

uint64_t Metrics::SampledInputMetric::getSeed() const
{
    return this->seed;
}
