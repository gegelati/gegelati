#include "dimensions/requirement.h"

const Data::DataType& Dimensions::Requirement::getDataType() const noexcept
{
    return this->dataType;
}

bool Dimensions::Requirement::accepts(const Data::DataView& view) const
{
    return view.getElementType() == *this->dataType.elementType &&
           view.getType().canContain(this->dataType) &&
           this->constraint->accepts(view);
}

bool Dimensions::Requirement::isCompatibleWith(const Requirement& consumer) const noexcept
{
    return *this->dataType.elementType == *consumer.getDataType().elementType &&
           this->dataType.canContain(consumer.dataType, 0) &&
           this->constraint->isCompatibleWith(*consumer.constraint);
}

bool Dimensions::Requirement::operator==(const Requirement& other) const noexcept
{
    return this->dataType == other.dataType && this->constraint->equals(*other.constraint);
}

bool Dimensions::Requirement::operator!=(const Requirement& other) const noexcept
{
    return !(*this == other);
}

const Constraints::Constraint& Dimensions::Requirement::getConstraint() const noexcept
{
    return *this->constraint;
}

std::string Dimensions::Requirement::toString() const
{
    return "Requirement{\n\t" + this->dataType.toString() + ",\n\tRequirement: " + this->constraint->toString() + "\n}";
}

std::string Dimensions::Requirement::summary() const
{
    return this->dataType.summary() + " in " + this->constraint->toString();
}

bool Dimensions::Requirement::acceptListViews(const std::vector<Requirement>& requirements, const std::vector<Data::DataView>& views)
{
    if(requirements.size() != views.size()) {
        return false;
    }
    for(size_t idx = 0; idx < requirements.size(); idx++) {
        if(!requirements.at(idx).accepts(views.at(idx))) {
            return false;
        }
    }
    return true;
}

bool Dimensions::Requirement::acceptListValues(const std::vector<Requirement>& requirements, const std::vector<Data::DataValue>& values)
{
    std::vector<Data::DataView> views;
    for(const Data::DataValue& value: values) {
        views.push_back(value.view());
    }
    return acceptListViews(requirements, views);
}

std::ostream& Dimensions::operator<<(std::ostream& os, const Requirement& requirement)
{
    return os << requirement.toString();
}
