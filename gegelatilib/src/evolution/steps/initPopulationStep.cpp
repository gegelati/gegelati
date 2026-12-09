#include "evolution/steps/initPopulationStep.h"

#include <stdexcept>

Evolution::InitPopulationStep::InitPopulationStep(std::string individuals, std::string representation, size_t size,
                                                  std::string mutator, std::string generator, std::string name)
    : Module(std::move(name)), individuals{std::move(individuals)}, representation{std::move(representation)}, size{size}, mutator{std::move(mutator)},
      generator{std::move(generator)}
{
    this->require(this->representation);
    this->require(this->mutator);
    this->require(this->generator);
    this->provide(this->individuals);
}

std::string Evolution::InitPopulationStep::details() const
{
    return std::to_string(this->size) + " individuals";
}

void Evolution::InitPopulationStep::apply(EvolutionData& data)
{
    // Get the data.
    const Mutation::Mutator& usedMutator = *data.get<Mutation::Mutator>(this->mutator);
    const std::shared_ptr<const Representations::Representation> usedRepresentation
        = data.get<const Representations::Representation>(this->representation);
    const GraphBased::GenotypeGenerator& usedGenerator = *data.get<GraphBased::GenotypeGenerator>(this->generator);

    // Create the individuals.
    std::shared_ptr<std::vector<std::shared_ptr<Individual>>> createdIndividuals
        = std::make_shared<std::vector<std::shared_ptr<Individual>>>(
            Mutation::initIndividuals(usedMutator, usedRepresentation, usedGenerator, this->size, data.rng));

    // Store them.
    data.set(this->individuals, std::move(createdIndividuals));
}
