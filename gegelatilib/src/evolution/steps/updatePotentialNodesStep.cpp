#include "evolution/steps/updatePotentialNodesStep.h"

#include <memory>
#include <stdexcept>
#include <vector>

#include "individual.h"
#include "mutation/nodeTransferMutation.h"

void Evolution::UpdatePotentialNodesStep::apply(EvolutionData& data)
{
    // Get the data.
    Mutation::NodeTransferMutation* transfer = dynamic_cast<Mutation::NodeTransferMutation*>(data.get<Mutation::Mutator>(this->mutator).get());
    if(transfer == nullptr) {
        throw std::runtime_error("Evolution::UpdatePotentialNodesStep: the mutator " + this->mutator + " must be a NodeTransferMutation");
    }
    const std::vector<std::shared_ptr<Individual>>& potentialIndividuals = *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals);

    // Update the mutation, in place: there is nothing to store.
    transfer->setPotentialNodes(std::make_shared<const std::vector<std::shared_ptr<const Individual>>>(potentialIndividuals.begin(), potentialIndividuals.end()));
}
