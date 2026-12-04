#include "evolution/steps/reproduceStep.h"


std::string Evolution::ReproduceStep::details() const
{
    return std::to_string(this->nbOffspring) + " offspring";
}

void Evolution::ReproduceStep::apply(EvolutionData& data)
{
    const std::vector<std::shared_ptr<Individual>>& parents = *data.get<std::vector<std::shared_ptr<Individual>>>(this->parents);
    const Reproduction::Reproducer& usedReproducer = *data.get<Reproduction::Reproducer>(this->reproducer);
    data.set(this->offspring, std::make_shared<std::vector<std::shared_ptr<Individual>>>(
        usedReproducer.reproduce(std::vector<std::shared_ptr<const Individual>>(parents.begin(), parents.end()), this->nbOffspring, data.rng)));
}
