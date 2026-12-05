#include "constraints/unconstrainedData.h"

bool Constraints::UnconstrainedData::accepts(const Data::DataView&) const
{
    return true;
}

bool Constraints::UnconstrainedData::isCompatibleWith(const Constraint& consumer) const
{
    return dynamic_cast<const UnconstrainedData*>(&consumer) != nullptr;
}

bool Constraints::UnconstrainedData::equals(const Constraint& other) const
{
    return dynamic_cast<const UnconstrainedData*>(&other) != nullptr;
}

std::shared_ptr<const Constraints::Constraint> Constraints::UnconstrainedData::cloneSharedPtr() const
{
    return std::make_shared<const UnconstrainedData>(*this);
}

std::string Constraints::UnconstrainedData::toString() const
{
    return "unconstrained";
}
