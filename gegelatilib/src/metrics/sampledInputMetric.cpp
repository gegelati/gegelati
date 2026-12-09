#include "metrics/sampledInputMetric.h"

std::unique_ptr<Metrics::Metric> Metrics::SampledInputMetric::cloneEmptyPtr() const
{
    return std::make_unique<SampledInputMetric>(this->probability, this->maxInputs);
}

void Metrics::SampledInputMetric::extractBeforeExecution(const uint64_t& hash, const Individual& individual, const std::vector<Data::DataValue>& inputs, const Evaluation::Problem& problem)
{
    // The draws of an evaluation depend on its hash only.
    if(!this->isSeeded) {
        this->rng.setSeed(hash);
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
    return InputMetric::staticHash();
}

double Metrics::SampledInputMetric::getProbability() const
{
    return this->probability;
}

size_t Metrics::SampledInputMetric::getMaxInputs() const
{
    return this->maxInputs;
}
