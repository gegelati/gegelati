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

std::vector<std::string> Representations::TPG::getCodeFunctions() const
{
    // The last score wins if several are equal, and a NaN is the lowest score, as in executeGenotype.
    std::vector<std::string> functions = Representation::getCodeFunctions();
    functions.push_back(
        "static int bestProgram(double *results, int nb) {\n"
        "\tint bestProgram = 0;\n"
        "\tdouble bestScore = (isnan(results[0]))? -INFINITY : results[0];\n"
        "\tfor (int i = 1; i < nb; i++) {\n"
        "\t\tdouble challengerScore = (isnan(results[i]))? -INFINITY : results[i];\n"
        "\t\tif (challengerScore >= bestScore) {\n"
        "\t\t\tbestProgram = i;\n"
        "\t\t\tbestScore = challengerScore;\n"
        "\t\t}\n"
        "\t}\n"
        "\treturn bestProgram;\n"
        "}\n");
    return functions;
}

void Representations::TPG::generateGenotypeCode(std::ostream& out, const GraphBased::Genotype& genotype, const std::string& output) const
{
    const GraphBased::NodeGroup& group = genotype.getNodeGroup(0);

    // The members and the vertices have the same inputs as this one.
    std::string inputs;
    for(size_t idx = 0; idx < this->dimensionFlow.getInputDimensions().size(); idx++) {
        inputs += "in" + std::to_string(idx + 1) + ", ";
    }

    // The effective nodes.
    std::vector<size_t> effectiveNodes;
    for(size_t idx = 0; idx < group.getSize(); idx++) {
        if(!group.getNode(idx).getIsIntron()) {
            effectiveNodes.push_back(idx);
        }
    }
    if(effectiveNodes.empty()) {
        throw std::runtime_error("Representations::TPG::generateGenotypeCode: no effective node.");
    }

    // The score of each member.
    out << "\tdouble scores[" << effectiveNodes.size() << "];\n";
    for(size_t idx = 0; idx < effectiveNodes.size(); idx++) {
        const std::shared_ptr<const Individual>& member = group.getNode(effectiveNodes.at(idx)).getValue(0).getScalar<std::shared_ptr<const Individual>>();
        const std::string name = member->getRepresentation().getName() + "_" + std::to_string(member->getIndividualID());
        out << "\t" << name << "(" << inputs << "&scores[" << idx << "]);\n";
    }

    // The destination of the best member: an action or another vertex.
    out << "\n"
        << "\tswitch (bestProgram(scores, " << effectiveNodes.size() << ")) {\n";
    for(size_t idx = 0; idx < effectiveNodes.size(); idx++) {
        const Data::DataValue& destination = group.getNode(effectiveNodes.at(idx)).getValue(1);
        if(destination.getElementType() == typeid(size_t)) {
            out << "\t\tcase " << idx << ": " << output << "[0] = " << destination.getScalar<size_t>() << "; break;\n";
        } else {
            const std::shared_ptr<const Individual>& vertex = destination.getScalar<std::shared_ptr<const Individual>>();
            const std::string name = vertex->getRepresentation().getName() + "_" + std::to_string(vertex->getIndividualID());
            out << "\t\tcase " << idx << ": " << name << "(" << inputs << output << "); break;\n";
        }
    }
    out << "\t}\n";
}
