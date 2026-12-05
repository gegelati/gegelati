#include "constraints/individualConstraint.h"

#include "constraints/unconstrainedData.h"
#include "dimensions/dimensionFlow.h"
#include "individual.h"

bool Constraints::IndividualConstraint::accepts(const Data::DataView& view) const
{
    if(!view || !Data::sameElementType(view.getElementType(), typeid(std::shared_ptr<const Individual>))) {
        return false;
    }
    const std::shared_ptr<const Individual>& individual = view.getScalar<std::shared_ptr<const Individual>>();
    if(individual == nullptr || !individual->isValid()) {
        return false;
    }

    // The individual must accept the inputs, and its output must satisfy the output constraint.
    const Dimensions::DimensionFlow& flow = individual->getRepresentation().getDimensionFlow();
    return Dimensions::DimensionFlow::acceptsRequirements(this->inputDimensions, flow.getInputDimensions()) &&
           flow.getOutputDimension().getConstraint().isCompatibleWith(*this->outputConstraint);
}

bool Constraints::IndividualConstraint::isCompatibleWith(const Constraint& consumer) const
{
    const IndividualConstraint* individualConsumer = dynamic_cast<const IndividualConstraint*>(&consumer);
    if(individualConsumer == nullptr) {
        return dynamic_cast<const UnconstrainedData*>(&consumer) != nullptr;
    }
    return this->inputDimensions == individualConsumer->inputDimensions &&
           this->outputConstraint->isCompatibleWith(*individualConsumer->outputConstraint);
}

bool Constraints::IndividualConstraint::equals(const Constraint& other) const
{
    const IndividualConstraint* individualOther = dynamic_cast<const IndividualConstraint*>(&other);
    return individualOther != nullptr && this->inputDimensions == individualOther->inputDimensions &&
           this->outputConstraint->equals(*individualOther->outputConstraint);
}

std::shared_ptr<const Constraints::Constraint> Constraints::IndividualConstraint::cloneSharedPtr() const
{
    return std::make_shared<const IndividualConstraint>(*this);
}

std::string Constraints::IndividualConstraint::toString() const
{
    std::string text = "individual with inputs (";
    for(size_t idx = 0; idx < this->inputDimensions.size(); idx++) {
        if(idx > 0) {
            text += ", ";
        }
        text += this->inputDimensions[idx].summary();
    }
    return text + ") and output in " + this->outputConstraint->toString();
}
