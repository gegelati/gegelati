#include "representations/LGP.h"

#include "individual.h"
#include "util/nativeType.h"

std::unique_ptr<Representations::Representation> Representations::LGP::cloneOnlyRepresentation() const
{
    auto clone = std::make_unique<Representations::LGP>(
        this->dimensionFlow.getInputDimensions(), this->registersType,
        this->iSet, this->outputRegistersType,
        this->nbLinesMin, this->nbLinesMax,
        this->getName(), this->representationColor,
        this->nbWeights, this->weightRange
    );
    return clone;
}

const Instructions::Set& Representations::LGP::getInstructionSet()
{
    return this->iSet;
}

void Representations::LGP::setLargestAddressSpace()
{
    const Data::DataType weightType = Data::DataType::type<double>();
    this->largestAddressSpace = 0;
    for(size_t idx = 0; idx < this->iSet.getNbInstructions(); idx++) {
        const Instructions::Instruction& instruction = this->iSet.getInstruction(idx);
        for(const Data::DataType& instrType: instruction.getOperandTypes()) {
            for(const Dimensions::Requirement& inputReq: this->dimensionFlow.getInputDimensions()) {
                this->largestAddressSpace = std::max(this->largestAddressSpace, inputReq.getDataType().getAddressSpace(instrType));
            }
            this->largestAddressSpace = std::max(this->largestAddressSpace, this->registersType.getAddressSpace(instrType));
            this->largestAddressSpace = std::max(this->largestAddressSpace, this->nbWeights * weightType.getAddressSpace(instrType));
        }
    }
}

void Representations::LGP::setGenotypeConstraint()
{
    GraphBased::NodeConstraint instructionNodes;

    // Value Requirements for register
    instructionNodes.addConstraint(Constraints::NumericRange<size_t>::between(0, this->registersType.totalElements() - 1));
    
    // Value requirements for instruction
    instructionNodes.addConstraint(Constraints::NumericRange<size_t>::between(0, this->iSet.getNbInstructions() - 1));

    // Value requirements for input type (the registers, the inputs, then the weights) and index
    for(size_t idx = 0; idx < this->iSet.getMaxNbOperands(); idx++) {
        instructionNodes.addConstraint(Constraints::NumericRange<size_t>::between(0, this->sourceTypes.size() - 1));
        instructionNodes.addConstraint(Constraints::NumericRange<size_t>::between(0, this->largestAddressSpace - 1));
    }

    this->genotypeConstraint = std::make_unique<GraphBased::GenotypeConstraint>(instructionNodes, this->nbLinesMin, this->nbLinesMax);

    // The weights: a second group with one weight per node, always the same number of them.
    if(this->nbWeights > 0) {
        GraphBased::NodeConstraint weightNodes;
        weightNodes.addConstraint(this->weightRange);
        this->genotypeConstraint->addNodeConstraint(weightNodes, this->nbWeights, this->nbWeights);
    }
}



std::pair<size_t, size_t> Representations::LGP::findOperand(const GraphBased::GPNode& node, size_t idxOperand, const Data::DataType& operandType) const
{
    // The first two values of the node are the output register and the function.
    size_t source = node.getValue(idxOperand * 2 + 2).getScalar<size_t>();
    const size_t index = node.getValue(idxOperand * 2 + 3).getScalar<size_t>();

    const size_t weightsSource = this->dimensionFlow.getInputDimensions().size() + 1;
    size_t addressSpace = this->sourceTypes[source].getAddressSpace(operandType);
    while(addressSpace == 0 || (source == weightsSource && operandType.rank > 0)) {
        source = (source + 1) % this->sourceTypes.size();
        addressSpace = this->sourceTypes[source].getAddressSpace(operandType);
    }
    // Same as getFittingAddress, without computing the address space again.
    return {source, this->sourceTypes[source].getValidAddress(operandType, index % addressSpace)};
}

std::vector<size_t> Representations::LGP::elementsOf(const Data::DataType& source, const Data::DataType& type, size_t address) const
{
    const size_t firstElement = source.offsetOf(address);
    const Data::DataType window = Data::DataType::subView(type, source);
    std::vector<size_t> elements;
    for(size_t idx = 0; idx < window.totalElements(); idx++) {
        elements.push_back(firstElement + window.offsetOf(idx));
    }
    return elements;
}

void Representations::LGP::detectIntronNodes(GraphBased::Genotype& genotype) const
{
    if(genotype.getSize() == 0) {
        return;
    }

    // The output registers are read at the end of the execution.
    GraphBased::NodeGroup& instructions = genotype.getNodeGroup(0);
    std::vector<bool> usefulRegisters(this->registersType.totalElements(), false);
    const std::vector<size_t> outputElements = this->elementsOf(this->registersType, this->outputRegistersType, 0);
    for(size_t element: outputElements) {
        usefulRegisters[element] = true;
    }

    for(size_t reverseIdx = instructions.getSize(); reverseIdx > 0; reverseIdx--) {
        GraphBased::GPNode& node = instructions.getNode(reverseIdx - 1);
        const size_t outputIndex = node.getValue(0).getScalar<size_t>();
        const size_t functionIndex = node.getValue(1).getScalar<size_t>();
        const Instructions::Instruction& instruction = this->iSet.getInstruction(functionIndex);
        // An instruction is useful if it writes a register read afterwards, and the registers it writes are not read before it.
        bool isUseful = false;
        const std::vector<size_t> writtenElements = this->elementsOf(
            this->registersType, instruction.getOutputType(), this->registersType.getFittingAddress(instruction.getOutputType(), outputIndex));
        for(size_t element: writtenElements) {
            isUseful = isUseful || usefulRegisters[element];
            usefulRegisters[element] = false;
        }
        node.setIsIntron(!isUseful);

        if(!isUseful) {
            continue;
        }

        for(size_t idxOperand = 0; idxOperand < instruction.getNbOperands(); idxOperand++) {
            const Data::DataType& operandType = instruction.getOperandTypes().at(idxOperand);
            const auto [source, address] = this->findOperand(node, idxOperand, operandType);
            if(source == 0) {
                for(size_t element: this->elementsOf(this->registersType, operandType, address)) {
                    usefulRegisters[element] = true;
                }
            }
        }
    }
}

Data::DataValue Representations::LGP::executeGenotype(
    const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const
{
    // Effective nodes are iterated in place, no intermediate container.
    const GraphBased::NodeGroup& instructionGroup = genotype.getNodeGroup(0);
    const size_t weightsSource = this->dimensionFlow.getInputDimensions().size() + 1;

    /// Registers used as internal memory.
    Data::DataValue registers = Data::DataValue::zeros<double>(this->registersType);

    // The registers, then the declared part of each input.
    std::vector<Data::DataView> sources;
    sources.reserve(inputSources.size() + 1);
    sources.push_back(registers.view());
    for(size_t idx = 0; idx < inputSources.size(); idx++) {
        sources.push_back(inputSources[idx].getSubView(this->sourceTypes[idx + 1], 0));
    }

    std::vector<Data::DataView> operands;
    operands.reserve(this->iSet.getMaxNbOperands());
    size_t nbExecuted = 0;

    for(size_t idxNode = 0; idxNode < instructionGroup.getSize(); idxNode++) {
        const GraphBased::GPNode& node = instructionGroup.getNode(idxNode);
        if(node.getIsIntron()) {
            continue;
        }

        size_t outputIndex = node.getValue(0).getScalar<size_t>();
        size_t functionIndex = node.getValue(1).getScalar<size_t>();

        const Instructions::Instruction& instruction = this->iSet.getInstruction(functionIndex);
        operands.clear();

        size_t nbOperands = instruction.getNbOperands();
        for(size_t idxOp = 0; idxOp < nbOperands; idxOp++){
            const Data::DataType& operandType = instruction.getOperandTypes()[idxOp];
            const auto [source, address] = this->findOperand(node, idxOp, operandType);
            // A weight is read in its node, without copy.
            operands.push_back(source == weightsSource ? genotype.getNodeGroup(1).getNode(address).getValue(0).view()
                                                       : sources[source].getSubView(operandType, address));
        }

        size_t outputLocation = this->registersType.getFittingAddress(instruction.getOutputType(), outputIndex);
        instruction.executeInto(operands, registers, outputLocation);
        nbExecuted++;
    }


    // Return the output registers
    return registers.getSubValue<double>(this->outputRegistersType, 0);
}

void Representations::LGP::generateGenotypeCode(std::ostream& out, const GraphBased::Genotype& genotype, const std::string& output) const
{
    // The registers and the weights.
    out << "\tdouble reg[" << this->registersType.totalElements() << "] = {0};\n";
    if(this->nbWeights > 0) {
        out << "\tconst double weights[" << this->nbWeights << "] = {";
        for(size_t idx = 0; idx < this->nbWeights; idx++) {
            out << (idx > 0 ? ", " : "") << genotype.getNodeGroup(1).getNode(idx).getValue(0).getScalar<double>();
        }
        out << "};\n";
    }

    // The effective lines.
    const GraphBased::NodeGroup& instructionGroup = genotype.getNodeGroup(0);
    for(size_t idx = 0; idx < instructionGroup.getSize(); idx++) {
        if(!instructionGroup.getNode(idx).getIsIntron()) {
            this->generateLineCode(out, instructionGroup.getNode(idx));
        }
    }

    // The output registers.
    const std::vector<size_t> outputElements = this->elementsOf(this->registersType, this->outputRegistersType, 0);
    for(size_t idx = 0; idx < outputElements.size(); idx++) {
        out << "\t" << output << "[" << idx << "] = reg[" << outputElements[idx] << "];\n";
    }
}

void Representations::LGP::generateLineCode(std::ostream& out, const GraphBased::GPNode& node) const
{
    const size_t outputIndex = node.getValue(0).getScalar<size_t>();
    const size_t functionIndex = node.getValue(1).getScalar<size_t>();
    const Instructions::Instruction& instruction = this->iSet.getInstruction(functionIndex);
    if(!instruction.isPrintable()) {
        throw std::runtime_error("Representations::LGP::generateLineCode: the instruction " + std::to_string(functionIndex) + " of "
                                 + this->getName() + " (see getInstructionSet) has no print template, it cannot be written in C");
    }
    const Data::DataType outputType = instruction.getOutputType();
    const std::vector<size_t> writtenElements = this->elementsOf(this->registersType, outputType, this->registersType.getFittingAddress(outputType, outputIndex));

    out << "\t{\n";
    const std::vector<std::string> operandNames = this->generateOperandsCode(out, node, instruction);
    if(outputType.rank == 0) {
        out << "\t\t" << instruction.generateCode("reg[" + std::to_string(writtenElements.at(0)) + "]", operandNames) << "\n";
    } else {
        // An array is written in a variable, then copied in the registers.
        std::string dimensions;
        for(size_t axis = 0; axis < outputType.rank; axis++) {
            dimensions += "[" + std::to_string(outputType.dimensions[axis]) + "]";
        }
        out << "\t\tdouble result" << dimensions << ";\n"
            << "\t\t" << instruction.generateCode("result", operandNames) << "\n";
        for(size_t idx = 0; idx < writtenElements.size(); idx++) {
            out << "\t\treg[" << writtenElements[idx] << "] = ((const double*)result)[" << idx << "];\n";
        }
    }
    out << "\t}\n";
}

std::vector<std::string> Representations::LGP::generateOperandsCode(std::ostream& out, const GraphBased::GPNode& node, const Instructions::Instruction& instruction) const
{
    const size_t weightsSource = this->dimensionFlow.getInputDimensions().size() + 1;
    std::vector<std::string> names;
    for(size_t idxOperand = 0; idxOperand < instruction.getNbOperands(); idxOperand++) {
        const Data::DataType& operandType = instruction.getOperandTypes().at(idxOperand);
        const auto [source, address] = this->findOperand(node, idxOperand, operandType);

        // The value, "reg[3]", or the ones of an array, "in1[4], in1[5]".
        const std::string sourceName = (source == 0) ? "reg" : (source == weightsSource) ? "weights" : "in" + std::to_string(source);
        std::string values;
        for(size_t element: this->elementsOf(this->sourceTypes[source], operandType, address)) {
            values += (values.empty() ? "" : ", ") + sourceName + "[" + std::to_string(element) + "]";
        }

        const std::string type = Util::NativeType::get(operandType).name;
        const std::string name = "op" + std::to_string(idxOperand + 1);
        if(operandType.rank == 0) {
            out << "\t\tconst " << type << " " << name << " = " << values << ";\n";
        } else {
            std::string dimensions;
            for(size_t axis = 0; axis < operandType.rank; axis++) {
                dimensions += "[" + std::to_string(operandType.dimensions[axis]) + "]";
            }
            out << "\t\tconst " << type << " " << name << dimensions << " = {" << values << "};\n";
        }
        names.push_back(name);
    }
    return names;
}
