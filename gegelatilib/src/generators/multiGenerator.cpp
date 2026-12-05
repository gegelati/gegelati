#include "generators/multiGenerator.h"

#include <numeric>
#include <stdexcept>

void Generators::MultiGenerator::addGenerator(const DataValueGenerator& generator, double weight)
{
    if(weight < 0) {
        throw std::runtime_error("MultiGenerator:addGenerator: Weight should be positive.");
    }
    this->generators.push_back(generator.cloneUniquePtr());
    this->weights.push_back(weight);
}

const Generators::DataValueGenerator& Generators::MultiGenerator::sampleGenerator(RNG::RNG& rng) const
{
    if(this->generators.empty()) {
        throw std::runtime_error("MultiGenerator::sampleGenerator: there is no generator to sample from.");
    }

    const double totalWeight = std::accumulate(this->weights.begin(), this->weights.end(), 0.0);
    const double randomValue = rng.uniformSample<double>(0.0, totalWeight);

    size_t index = 0;
    double cumulativeWeight = this->weights.at(0);
    while(cumulativeWeight <= randomValue && index < this->generators.size() - 1) {
        index++;
        cumulativeWeight += this->weights.at(index);
    }
    return *this->generators.at(index);
}

Data::DataValue Generators::MultiGenerator::initialize(RNG::RNG& rng) const
{
    return this->sampleGenerator(rng).initialize(rng);
}

Data::DataValue Generators::MultiGenerator::mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const
{
    return this->sampleGenerator(rng).mutate(currentValue, rng);
}

std::unique_ptr<Generators::DataValueGenerator> Generators::MultiGenerator::cloneUniquePtr() const
{
    std::unique_ptr<MultiGenerator> clone = std::make_unique<MultiGenerator>();
    for(size_t idx = 0; idx < this->generators.size(); idx++) {
        clone->addGenerator(*this->generators.at(idx), this->weights.at(idx));
    }
    return clone;
}
