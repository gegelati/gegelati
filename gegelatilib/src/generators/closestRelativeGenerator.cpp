#include "generators/closestRelativeGenerator.h"

#include <map>

#include "util/individualUtils.h"

Data::DataValue Generators::ClosestRelativeGenerator::mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const
{
    const uint64_t currentID = currentValue.getScalar<std::shared_ptr<const Individual>>()->getIndividualID();
    const std::map<uint64_t, std::shared_ptr<const Individual>> candidates = Util::makeOrderedIndex(this->values);

    // The closer the candidate, the higher its fitness.
    const std::map<uint64_t, double> distances = this->lineage->getDistances(currentID);
    std::map<uint64_t, double> fitness;
    for(const auto& [candidateID, candidate]: candidates) {
        fitness.emplace(candidateID, -distances.at(candidateID));
    }

    const uint64_t selectedID = this->selector->select(fitness, 1, rng).at(0);
    return Data::DataValue::scalar<std::shared_ptr<const Individual>>(candidates.at(selectedID));
}

std::unique_ptr<Generators::DataValueGenerator> Generators::ClosestRelativeGenerator::cloneUniquePtr() const
{
    return std::make_unique<ClosestRelativeGenerator>(this->values, this->lineage, this->selector);
}
