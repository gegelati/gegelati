#include "generators/individualValueArchiveGenerator.h"

#include <set>

#include "individual.h"

Data::DataValue Generators::IndividualValueArchiveGenerator::mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const
{
    if(typeid(std::shared_ptr<const Individual>) != currentValue.getElementType()) {
        return this->initialize(rng);
    }
    std::shared_ptr<const Individual> currentIndividual = currentValue.getScalar<std::shared_ptr<const Individual>>();

    size_t nbAnswers = (this->archive->size() > 0) ? this->archive->getOutputAt(0).getDimensions()[0] : 0;
    std::unique_ptr<GraphBased::Genotype> genotype;
    bool isUnique = false;
    for(size_t idxTry = 0; idxTry < this->MaxTries && !isUnique; idxTry++) {
        genotype = this->mutator->mutateGenotype(currentIndividual->getGenotype(), *this->generator, rng);
        this->representation->detectIntronNodes(*genotype);

        // Answers of the archive equal, so far, to the answers of the mutated genotype.
        std::set<size_t> remainingAnswers;
        for(size_t idxAnswer = 0; idxAnswer < nbAnswers; idxAnswer++) {
            remainingAnswers.insert(idxAnswer);
        }

        for(size_t idxInput = 0; idxInput < this->archive->size() && !remainingAnswers.empty(); idxInput++) {
            double currentOutput = this->representation->execute(*genotype, this->archive->getInputsAt(idxInput)).getScalar<double>();
            auto archiveOutputs = this->archive->getOutputAt(idxInput).getData<double>();
            for(auto it = remainingAnswers.begin(); it != remainingAnswers.end();) {
                if(currentOutput == archiveOutputs[*it]) {
                    it++;
                } else {
                    it = remainingAnswers.erase(it);
                }
            }
        }

        isUnique = remainingAnswers.empty();
    }
    std::shared_ptr<const Individual> mutatedIndividual = std::make_shared<Individual>(this->representation, std::move(genotype));
    return Data::DataValue::scalar<std::shared_ptr<const Individual>>(mutatedIndividual);
}

std::unique_ptr<Generators::DataValueGenerator> Generators::IndividualValueArchiveGenerator::cloneUniquePtr() const
{
    return std::make_unique<IndividualValueArchiveGenerator>(this->archive, this->representation, this->mutator, this->generator);
}
