/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019)
 * Nicolas Sourbier <nsourbie@insa-rennes.fr> (2020)
 * Quentin Vacher <qvacher@insa-rennes.fr> (2025)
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

#include <algorithm>

#include "instructions/set.h"

bool Instructions::Set::add(std::shared_ptr<const Instruction> instruction)
{
    this->instructions.push_back(std::move(instruction));

    return true;
}

unsigned int Instructions::Set::getNbInstructions() const
{
    return (unsigned int)this->instructions.size();
}

const Instructions::Instruction& Instructions::Set::getInstruction(
    const uint64_t i) const
{
    return *this->instructions.at(i);
}

unsigned int Instructions::Set::getMaxNbOperands() const
{
    unsigned int maxNbOperands = 0;
    for (const std::shared_ptr<const Instruction>& instruction : this->instructions) {
        unsigned int nbOperands = instruction->getNbOperands();
        maxNbOperands = (nbOperands > maxNbOperands) ? nbOperands : maxNbOperands;
    }
    return maxNbOperands;
}

Instructions::Set Instructions::Set::filterInstructionSet(const std::vector<Data::DataType>& inputRequirements, const Data::DataType& outputRequirement) const
{
    if(inputRequirements.size() == 0) {
        throw std::runtime_error("Instructions::Set::filterInstructionSet: cannot filter with empty requirements list.");
    }
    Set filteredSet;
    for (const std::shared_ptr<const Instruction>& instruction : this->instructions) {
        if(instruction->handleInputTypes(inputRequirements) && instruction->handleOutputType(outputRequirement)) {
            filteredSet.add(instruction);
        }
    }
    return filteredSet;
}