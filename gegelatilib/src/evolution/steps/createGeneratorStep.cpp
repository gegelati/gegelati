#include "evolution/steps/createGeneratorStep.h"

#include <memory>

#include "graphBased/genotypeGenerator.h"
#include "representations/representation.h"

void Evolution::CreateGeneratorStep::apply(EvolutionData& data)
{
    const std::shared_ptr<const Representations::Representation> usedRepresentation
        = data.get<const Representations::Representation>(this->representation);
    data.set(this->generator, std::shared_ptr<GraphBased::GenotypeGenerator>(usedRepresentation->getGenotypeConstraint().makeGenerator()));
}
