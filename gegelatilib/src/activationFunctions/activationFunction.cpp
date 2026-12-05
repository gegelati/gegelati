#include "activationFunctions/activationFunction.h"

const Dimensions::Requirement& ActivationFunctions::ActivationFunction::outputDimension() const
{
    return this->output;
}

const std::vector<Dimensions::Requirement>& ActivationFunctions::ActivationFunction::inputDimensions() const
{
    return this->inputs;
}
