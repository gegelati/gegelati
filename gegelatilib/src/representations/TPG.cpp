#include "representations/TPG.h"

#include <sstream>
#include <limits>

#include "constraints/individualConstraint.h"
#include "constraints/multiConstraint.h"

std::unique_ptr<Representations::Representation> Representations::TPG::cloneOnlyRepresentation() const
{
    auto clone = std::make_unique<Representations::TPG>(
        this->dimensionFlow.getInputDimensions(), this->nbActions,
        this->nbMembersMin, this->nbMembersMax,
        this->getName(), this->representationColor
    );
    return clone;
}

const size_t& Representations::TPG::getNbActions() const
{
    return this->nbActions;
}

void Representations::TPG::setGenotypeConstraint()
{
    GraphBased::NodeConstraint bidNodes;
    const std::vector<Dimensions::Requirement>& inputs = this->dimensionFlow.getInputDimensions();
    const Constraints::NumericRange<size_t> actions = Constraints::NumericRange<size_t>::between(0, this->nbActions - 1);

    // Member: an individual using the inputs of the TPG, and returning its bid.
    bidNodes.addConstraint(Constraints::IndividualConstraint(inputs, Constraints::NumericRange<double>::unbounded()));

    // Destination: an action, or another TPG individual returning an action.
    bidNodes.addConstraint(Constraints::MultiConstraint({actions.cloneSharedPtr(), Constraints::IndividualConstraint(inputs, actions).cloneSharedPtr()}));

    this->genotypeConstraint = std::make_unique<GraphBased::GenotypeConstraint>(bidNodes, this->nbMembersMin, this->nbMembersMax);
}

Data::DataValue Representations::TPG::executeGenotype(
    const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const
{
    const GraphBased::NodeGroup& group = genotype.getNodeGroup(0);

    double maxBid = -std::numeric_limits<double>::infinity();
    const GraphBased::GPNode* winner = nullptr;

    for(size_t idx = 0; idx < group.getSize(); idx++) {
        const GraphBased::GPNode& node = group.getNode(idx);
        if(node.getIsIntron()) {
            continue;
        }
        const std::shared_ptr<const Individual>& member = node.getValue(0).getScalar<std::shared_ptr<const Individual>>();
        double bid = member->execute(inputSources).getScalar<double>();
        // A NaN is the lowest bid.
        if(std::isnan(bid)) {
            bid = -std::numeric_limits<double>::infinity();
        }

        // The last node wins if several have the best bid.
        if(bid >= maxBid) {
            maxBid = bid;
            winner = &node;
        }
    }

    // A genotype without effective node cannot be executed.
    if(winner == nullptr) {
        throw std::out_of_range("Representations::TPG::executeGenotype: no effective node.");
    }

    if (typeid(size_t) == winner->getValue(1).getElementType()) {
        // Return action
        return winner->getValue(1).clone();
    } else {
        // Return action of tangled individual
        return winner->getValue(1).getScalar<std::shared_ptr<const Individual>>()->execute(inputSources);
    }
}
