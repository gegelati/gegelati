#include "generators/individualValueGenerator.h"

#include "individual.h"

Data::DataValue Generators::IndividualValueGenerator::initialize(RNG::RNG& rng) const
{
    std::shared_ptr<const Individual> individual = std::make_shared<Individual>(
        this->representation, this->mutator->initRandomGenotype(*this->generator, rng));
    return Data::DataValue::scalar<std::shared_ptr<const Individual>>(individual);
}

Data::DataValue Generators::IndividualValueGenerator::mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const
{
    if(typeid(std::shared_ptr<const Individual>) != currentValue.getElementType()) {
        return this->initialize(rng);
    }
    std::shared_ptr<const Individual> currentIndividual = currentValue.getScalar<std::shared_ptr<const Individual>>();
    std::shared_ptr<const Individual> mutatedIndividual = std::make_shared<Individual>(
        this->representation, this->mutator->mutateGenotype(currentIndividual->getGenotype(), *this->generator, rng));
    return Data::DataValue::scalar<std::shared_ptr<const Individual>>(mutatedIndividual);
}

std::unique_ptr<Generators::DataValueGenerator> Generators::IndividualValueGenerator::cloneUniquePtr() const
{
    return std::make_unique<IndividualValueGenerator>(this->representation, this->mutator, this->generator);
}
