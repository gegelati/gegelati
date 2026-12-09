/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019)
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

#include <iostream>
#include <stdexcept>
#include <string>

#include "evaluation/reinforcementEnvironment.h"


std::shared_ptr<Evaluation::ReinforcementEnvironment> Evaluation::ReinforcementEnvironment::cloneSharedPtr() const
{
    return NULL;
}

bool Evaluation::ReinforcementEnvironment::isCopyable() const
{
    return false;
}


const std::vector<Dimensions::Requirement>& Evaluation::ReinforcementEnvironment::getInputDimensions() const
{
    return this->inputDimensions;
}

const Dimensions::Requirement& Evaluation::ReinforcementEnvironment::getOutputDimension() const
{
    return this->outputDimension;
}

uint64_t Evaluation::ReinforcementEnvironment::getMaxSteps() const
{
    return this->maxSteps;
}

const std::vector<Data::DataValue>& Evaluation::ReinforcementEnvironment::getDataSources() const
{
    if(!Dimensions::Requirement::acceptListValues(this->inputDimensions, this->dataSources)) {
        std::string receivedSource;
        for(const auto& dataSource : this->dataSources) {
            receivedSource += dataSource.toString() + " ";
        }
        std::string expectedDims;
        for(const auto& inputDim : this->inputDimensions) {
            expectedDims += inputDim.toString() + " ";
        }
        throw std::runtime_error("Evaluation::ReinforcementEnvironment::getDataSources: Current dataSources does not correspond to the requirements.\nExpected: " + expectedDims + "\nRecieved: " + receivedSource);
    }
    return this->dataSources;
}

void Evaluation::ReinforcementEnvironment::doAction(const Data::DataValue& action)
{
    // Requirement::accepts also accepts bigger data, but an action must have exactly the shape of the output dimension.
    if (action.getType() != this->outputDimension.getDataType() || !this->outputDimension.accepts(action)) {
        throw std::runtime_error("Evaluation::ReinforcementEnvironment::doAction: the action does not satisfy the output dimension.\nExpected: " + this->outputDimension.toString() + "\nReceived: " + action.toShortString());
    }
    this->applyAction(action);
}

void Evaluation::ReinforcementEnvironment::render()
{
    throw std::runtime_error("Evaluation::ReinforcementEnvironment::render: this environment cannot be rendered, override render to show it");
}

size_t Evaluation::DiscreteReinforcementEnvironment::getNbActions() const
{
    return this->nbActions;
}

size_t Evaluation::ContinuousReinforcementEnvironment::getNbActions() const
{
    return this->nbActions;
}

double Evaluation::ContinuousReinforcementEnvironment::getMinAction() const
{
    return this->minAction;
}

double Evaluation::ContinuousReinforcementEnvironment::getMaxAction() const
{
    return this->maxAction;
}