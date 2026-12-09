#include "evolution/steps/reproduceStep.h"


std::string Evolution::ReproduceStep::details() const
{
    return std::to_string(this->nbOffspring) + " offspring";
}

void Evolution::ReproduceStep::apply(EvolutionData& data)
{
    // Get the data.
    const std::vector<std::shared_ptr<Individual>>& parentList = *data.get<std::vector<std::shared_ptr<Individual>>>(this->parents);
    const Reproduction::Reproducer& usedReproducer = *data.get<Reproduction::Reproducer>(this->reproducer);

    // Create the offspring.
    std::shared_ptr<std::vector<std::shared_ptr<Individual>>> createdOffspring
        = std::make_shared<std::vector<std::shared_ptr<Individual>>>(usedReproducer.reproduce(
            std::vector<std::shared_ptr<const Individual>>(parentList.begin(), parentList.end()), this->nbOffspring, data.rng));

    // Store them.
    data.set(this->offspring, std::move(createdOffspring));
}
