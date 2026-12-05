/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019 - 2020)
 * Nicolas Sourbier <nsourbie@insa-rennes.fr> (2020)
 * Quentin Vacher <qvacher@insa-rennes.fr> (2025)
 * Thomas Bourgoin <tbourgoi@insa-rennes.fr> (2021)
 *
 * GEGELATI is an open-source reinforcement learning framework for training
 * artificial intelligence based on Tangled Program Graphs (TPGs).
 *
 * This software is governed by the CeCILL-C license under French law and
 * abiding by the rules of distribution of free software. You can use,
 * modify and/ or redistribute the software under the terms of the CeCILL-C
 * license as circulated by CEA, CNRS and INRIA at the following URL
 * "http://www.cecill.info".
 *
 * As a counterpart to the access to the source code and rights to copy,
 * modify and redistribute granted by the license, users are provided only
 * with a limited warranty and the software's author, the holder of the
 * economic rights, and the successive licensors have only limited
 * liability.
 *
 * In this respect, the user's attention is drawn to the risks associated
 * with loading, using, modifying and/or developing or reproducing the
 * software by the user in light of its specific status of free software,
 * that may mean that it is complicated to manipulate, and that also
 * therefore means that it is reserved for developers and experienced
 * professionals having in-depth computer knowledge. Users are therefore
 * encouraged to load and test the software's suitability as regards their
 * requirements in conditions enabling the security of their systems and/or
 * data to be ensured and, more generally, to use and operate it in the
 * same conditions as regards security.
 *
 * The fact that you are presently reading this means that you have had
 * knowledge of the CeCILL-C license and that you accept its terms.
 */

#include <iostream>
#include <regex>
#include <search.h>
#include <valarray>

#include "data/constant.h"
#include "util/demangle.h"
#include "instructions/instruction.h"

using namespace Instructions;

#ifndef CODE_GENERATION
Instruction::Instruction() : operandTypes()
{
}
#endif // CODE_GENERATION

const std::vector<Data::DataType>& Instruction::
    getOperandTypes() const
{
    return this->operandTypes;
}

unsigned int Instructions::Instruction::getNbOperands() const
{
    return (unsigned int)this->operandTypes.size();
}

const Data::DataType Instructions::Instruction::getOutputType() const
{
    return this->outputType;
}

bool Instruction::checkOperandTypes(
    const std::vector<Data::DataView>& arguments) const
{
    if (arguments.size() != this->operandTypes.size()) {
        return false;
    }

    for (int i = 0; i < arguments.size(); i++) {
        if (arguments.at(i).getType() != this->operandTypes.at(i)) {
            return false;
        }
    }
    return true;
}

Data::DataValue Instruction::execute(
    const std::vector<Data::DataView>& arguments) const
{
    if (!this->checkOperandTypes(arguments)) {
        throw std::invalid_argument("Instruction::execute: Instruction operand type mismatch.");
    }
    throw std::logic_error("Instruction::execute must be overridden.");
}

bool Instruction::handleInputTypes(const std::vector<Data::DataType>& types) const
{
    for(const Data::DataType& operandType: this->operandTypes) {
        bool canOperandHandle = false;
        for(const Data::DataType& inputType: types) {
            if(Data::sameElementType(*operandType.elementType, *inputType.elementType) && inputType.canContain(operandType, 0)) {
                canOperandHandle = true;
                break;
            }
        }
        if(!canOperandHandle) {
            return false;
        }
    }
    return true;
}
bool Instruction::handleOutputType(const Data::DataType& type) const
{
    return (Data::sameElementType(*this->outputType.elementType, *type.elementType) && type.canContain(this->outputType, 0));
}

#ifdef CODE_GENERATION

Instruction::Instruction(std::string printTemplate)
    : printTemplate(printTemplate), operandTypes()
{
}

bool Instruction::isPrintable() const
{
    return !this->printTemplate.empty();
}

const std::string& Instruction::getPrintTemplate() const
{
    return this->printTemplate;
}

std::string Instruction::getPrintablePrimitiveOperandType(
    const uint64_t& opIdx) const
{
    std::string typeName =
        DEMANGLE_TYPEID_NAME(this->operandTypes.at(opIdx).elementType->name());
    std::regex arrayType(GET_PRINT_PRIMITIVE_OPERAND_TYPE);
    std::cmatch cm;
    std::string type;
    if (std::regex_match(typeName.c_str(), cm, arrayType)) {
        type = cm[2].str();
    }
    if (type == DEMANGLE_TYPEID_NAME(typeid(Data::Constant).name())) {
        type = "double";
    }
    // Default case
    return type;
}

#endif // CODE_GENERATION
