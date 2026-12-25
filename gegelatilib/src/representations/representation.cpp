
#include "representations/representation.h"

#include <limits>
#include <locale>
#include <sstream>

#include "individual.h"
#include "util/nativeType.h"

std::unique_ptr<Representations::Representation> Representations::Representation::cloneUniquePtr() const
{
    std::unique_ptr<Representations::Representation> clone = this->cloneOnlyRepresentation();
    for(const std::unique_ptr<ActivationFunctions::ActivationFunction>& function: this->outputFunctions) {
        clone->addOutputFunction(function->cloneUniquePtr());
    }
    return std::move(clone);
}

void Representations::Representation::addOutputFunction(std::unique_ptr<ActivationFunctions::ActivationFunction> function)
{
    this->dimensionFlow.addLayer(function->name(), function->inputDimensions(), function->outputDimension());
    if(!this->dimensionFlow.isValid()) {
        throw std::runtime_error("Representations::Representation::addOutputFunction: Function " + function->name() +" cannot be added to current flow: " + this->dimensionFlow.summary());
    }
    this->outputFunctions.push_back(std::move(function));
    
}

const GraphBased::GenotypeConstraint& Representations::Representation::getGenotypeConstraint() const
{
    return *this->genotypeConstraint;
}

bool Representations::Representation::isValid(const GraphBased::Genotype& genotype) const 
{
    if(this->genotypeConstraint == nullptr || genotype.getSize() != this->genotypeConstraint->size()) {
        // Not the same number of node groups
        return false;
    }


    // Check validity of each group
    for(size_t idxGroup = 0; idxGroup < genotype.getSize(); idxGroup++) {
        const GraphBased::NodeGroup& group = genotype.getNodeGroup(idxGroup);

        // Number of nodes in the group is wrong
        if(group.getSize() < this->genotypeConstraint->getRangeAt(idxGroup).first || group.getSize() > this->genotypeConstraint->getRangeAt(idxGroup).second){
            return false;
        }

        const GraphBased::NodeConstraint& nodeConstraint = this->genotypeConstraint->getNodeConstraintAt(idxGroup);

        // Check validity of each node
        for(size_t idxNode = 0; idxNode < group.getSize(); idxNode++) {
            const GraphBased::GPNode& node = group.getNode(idxNode);

            if(node.getSize() != nodeConstraint.size()) {
                // One node has an unexpected number of values
                return false;
            }

            // Check validity of each value (an individual is checked by an IndividualConstraint).
            for(size_t idxValue = 0; idxValue < node.getSize(); idxValue++) {
                if(!nodeConstraint.getConstraintAt(idxValue).accepts(node.getValue(idxValue))) {
                    return false;
                }
            }
        }
    }

    // Genotype is valid
    return true;
    
}

const Dimensions::DimensionFlow& Representations::Representation::getDimensionFlow() const
{
    return this->dimensionFlow;
}

std::string Representations::Representation::summary() const
{
    return this->dimensionFlow.summary();
}

Data::DataValue Representations::Representation::execute(
          const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const
{
    // Check inputs are valid
    if(!Dimensions::Requirement::acceptListViews(this->dimensionFlow.getInputDimensions(), inputSources)) {
        throw std::runtime_error("Representations::Representation::execute: Dimensions of the input sources are wrong");
    }

    Data::DataValue resultIndiv = this->executeGenotype(genotype, inputSources);
    for(const auto& function: this->outputFunctions) {
        resultIndiv = function->execute(resultIndiv);
    }
    return resultIndiv;
}

Data::DataValue Representations::Representation::execute(
          const GraphBased::Genotype& genotype, const std::vector<Data::DataValue>& inputSources) const
{
    // Convert inputs
    std::vector<Data::DataView> inputSourcesView;
    for(const Data::DataValue& value: inputSources) {
        inputSourcesView.push_back(value.view());
    }
    return this->execute(genotype, inputSourcesView);
}

void Representations::Representation::generateGenotypeCode(std::ostream& out, const GraphBased::Genotype& genotype, const std::string& output) const
{
    throw std::runtime_error("Representations::Representation::generateGenotypeCode: the representation " + this->getName() + " cannot be written in C");
}

std::vector<std::string> Representations::Representation::getCodeFunctions() const
{
    std::vector<std::string> functions;
    for(const std::unique_ptr<ActivationFunctions::ActivationFunction>& function: this->outputFunctions) {
        const std::string inputType = Util::NativeType::get(function->inputDimensions().at(0).getDataType()).name;
        const std::string outputType = Util::NativeType::get(function->outputDimension().getDataType()).name;
        std::ostringstream code;
        code.imbue(std::locale::classic());
        code.precision(std::numeric_limits<double>::max_digits10);
        code << "static void " << function->name() << "(const " << inputType << "* in, " << outputType << "* out)\n"
             << "{\n";
        function->generateCode(code, "in", "out");
        code << "}\n";
        functions.push_back(code.str());
    }
    return functions;
}

void Representations::Representation::generateCode(
          std::ostream& out, const GraphBased::Genotype& genotype, const std::vector<std::string>& functionNames) const
{
    // The result of each step is stored in an array read by the next one: "values0", "values1"... The last step writes in the output.
    std::string current = "output";
    for(size_t idx = 0; idx < this->outputFunctions.size(); idx++) {
        const Data::DataType& type = this->outputFunctions.at(idx)->inputDimensions().at(0).getDataType();
        out << "\t" << Util::NativeType::get(type).name << " values" << idx << "[" << type.totalElements() << "];\n";
    }
    if(!this->outputFunctions.empty()) {
        current = "values0";
    }
    this->generateGenotypeCode(out, genotype, current);
    for(size_t idx = 0; idx < this->outputFunctions.size(); idx++) {
        const std::string next = (idx + 1 < this->outputFunctions.size()) ? "values" + std::to_string(idx + 1) : "output";
        out << "\t" << functionNames.at(idx) << "(" << current << ", " << next << ");\n";
        current = next;
    }
}
