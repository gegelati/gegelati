#include "evolution/steps/mutateStep.h"

#include <stdexcept>

Evolution::MutateStep::MutateStep(std::string individuals, std::string mutator, std::string generator,
                                  size_t nbThreads, std::string name)
    : Module(std::move(name)), individuals{std::move(individuals)}, mutator{std::move(mutator)}, generator{std::move(generator)}, nbThreads{nbThreads}
{
    this->require(this->individuals);
    this->require(this->mutator);
    this->require(this->generator);
}

std::string Evolution::MutateStep::details() const
{
    return std::to_string(this->nbThreads) + " thread(s)";
}

void Evolution::MutateStep::apply(EvolutionData& data)
{
    // Get the data.
    const Mutation::Mutator& usedMutator = *data.get<Mutation::Mutator>(this->mutator);
    const std::vector<std::shared_ptr<Individual>>& mutatedIndividuals = *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals);
    const GraphBased::GenotypeGenerator& usedGenerator = *data.get<GraphBased::GenotypeGenerator>(this->generator);

    // Mutate the individuals, in place: there is nothing to store.
    Mutation::mutateIndividualsInParallel(usedMutator, mutatedIndividuals, usedGenerator, data.rng, this->nbThreads);
}
