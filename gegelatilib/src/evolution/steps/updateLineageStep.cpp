#include "evolution/steps/updateLineageStep.h"

#include "representations/representation.h"
#include "util/individualUtils.h"
#include "util/lineage.h"

void Evolution::UpdateLineageStep::apply(EvolutionData& data)
{
    // Get the living individuals: the ones of the lists, and the ones they reference.
    std::vector<std::shared_ptr<const Individual>> livingIndividuals;
    for(const std::string& key: this->individuals) {
        const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(key);
        livingIndividuals.insert(livingIndividuals.end(), list.begin(), list.end());
    }
    const std::vector<std::shared_ptr<const Individual>> referencedIndividuals = Util::getAllMemberIndividuals(livingIndividuals);
    livingIndividuals.insert(livingIndividuals.end(), referencedIndividuals.begin(), referencedIndividuals.end());

    // Keep the ones of the representation.
    const Representations::Representation& usedRepresentation = *data.get<const Representations::Representation>(this->representation);
    std::vector<std::shared_ptr<const Individual>> trackedIndividuals;
    for(const std::shared_ptr<const Individual>& individual: livingIndividuals) {
        if(&individual->getRepresentation() == &usedRepresentation) {
            trackedIndividuals.push_back(individual);
        }
    }

    // Update the family tree, in place.
    if(!data.has(this->lineage)) {
        data.set(this->lineage, std::make_shared<Util::Lineage>());
    }
    data.get<Util::Lineage>(this->lineage)->update(trackedIndividuals);
}
