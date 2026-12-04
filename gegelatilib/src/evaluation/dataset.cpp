#include "evaluation/dataset.h"


const std::vector<Dimensions::Requirement>& Evaluation::DataSet::getInputDimensions() const
{
    return this->inputDimensions;
}


const Dimensions::Requirement& Evaluation::DataSet::getOutputDimension() const
{
    return this->outputDimension;
}

void Evaluation::DataSet::addData(std::vector<Data::DataValue> inputs, Data::DataValue output)
{
    if(!Dimensions::Requirement::acceptListValues(this->inputDimensions, inputs)) {
        throw std::runtime_error("Evaluation::DataSet::addData: inputs not valid for the dataset's requirements");
    }
    if(!this->outputDimension.accepts(output)) {
        throw std::runtime_error("Evaluation::DataSet::addData: output not valid for the dataset's requirements");
    }
    this->samples.push_back(std::make_pair(std::move(inputs), std::move(output)));
}

void Evaluation::DataSet::removeData(size_t index)
{
    if(index >= this->size()) {
        throw std::runtime_error("Evaluation::DataSet::removeData: index out of dataset range");
    }
    this->samples.erase(this->samples.begin() + index);
}

void Evaluation::DataSet::setOutputAt(size_t index, Data::DataValue output)
{
    if(index >= this->size()) {
        throw std::runtime_error("Evaluation::DataSet::setOutputAt: index out of dataset range");
    }
    this->samples.at(index).second = std::move(output);
}

size_t Evaluation::DataSet::size() const
{
    return this->samples.size();
}

const std::vector<Data::DataValue>& Evaluation::DataSet::getInputsAt(size_t index) const
{
    if(index >= this->size()) {
        throw std::runtime_error("Evaluation::DataSet::getInputsAt: index out of dataset range");
    }
    return this->samples.at(index).first;
}

const Data::DataValue& Evaluation::DataSet::getOutputAt(size_t index) const
{
    if(index >= this->size()) {
        throw std::runtime_error("Evaluation::DataSet::getOutputAt: index out of dataset range");
    }
    return this->samples.at(index).second;
}

std::string Evaluation::DataSet::toString(size_t end, size_t start) const
{
    end = std::min(end, this->size());
    std::stringstream ss;

    ss << "DataSet with " << this->size() << " samples. Displaying samples " << start << " to " << end << ":\n";
    for(size_t idx = start; idx < end; idx++) {
        ss << " - Sample " << idx << ":\n";
        const std::vector<Data::DataValue>& inputs = this->getInputsAt(idx);
        for(size_t idxInput = 0; idxInput < inputs.size(); idxInput++) {
            ss << "    Input " << idxInput << ": " << inputs.at(idxInput).toShortString() << "\n";
        }
        ss << "     --> Target Output: " << this->getOutputAt(idx).toShortString() << "\n";
    }
    return ss.str();
}
