#include "constraints/constraint.h"

#include <stdexcept>

std::unique_ptr<Generators::DataValueGenerator> Constraints::Constraint::makeGenerator() const
{
    throw std::runtime_error("Constraints::Constraint::makeGenerator: no generator can be made from: " + this->toString());
}

std::ostream& Constraints::operator<<(std::ostream& os, const Constraint& constraint)
{
    return os << constraint.toString();
}

bool Constraints::operator==(const Constraint& a, const Constraint& b)
{
    return a.equals(b);
}

bool Constraints::operator!=(const Constraint& a, const Constraint& b)
{
    return !a.equals(b);
}
