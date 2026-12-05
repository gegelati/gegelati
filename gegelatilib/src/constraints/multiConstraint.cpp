#include "constraints/multiConstraint.h"

bool Constraints::MultiConstraint::accepts(const Data::DataView& view) const
{
    for(const std::shared_ptr<const Constraint>& constraint: this->constraints) {
        if(constraint->accepts(view)) {
            return true;
        }
    }
    return false;
}

bool Constraints::MultiConstraint::isCompatibleWith(const Constraint& consumer) const
{
    const MultiConstraint* multiConsumer = dynamic_cast<const MultiConstraint*>(&consumer);
    for(const std::shared_ptr<const Constraint>& constraint: this->constraints) {
        bool compatible = false;
        if(multiConsumer == nullptr) {
            compatible = constraint->isCompatibleWith(consumer);
        } else {
            for(const std::shared_ptr<const Constraint>& consumerConstraint: multiConsumer->constraints) {
                compatible = compatible || constraint->isCompatibleWith(*consumerConstraint);
            }
        }
        if(!compatible) {
            return false;
        }
    }
    return true;
}

bool Constraints::MultiConstraint::equals(const Constraint& other) const
{
    const MultiConstraint* multiOther = dynamic_cast<const MultiConstraint*>(&other);
    if(multiOther == nullptr || multiOther->constraints.size() != this->constraints.size()) {
        return false;
    }
    for(size_t idx = 0; idx < this->constraints.size(); idx++) {
        if(!this->constraints[idx]->equals(*multiOther->constraints[idx])) {
            return false;
        }
    }
    return true;
}

std::shared_ptr<const Constraints::Constraint> Constraints::MultiConstraint::cloneSharedPtr() const
{
    return std::make_shared<const MultiConstraint>(*this);
}

std::string Constraints::MultiConstraint::toString() const
{
    std::string text = "one of (";
    for(size_t idx = 0; idx < this->constraints.size(); idx++) {
        if(idx > 0) {
            text += ", ";
        }
        text += this->constraints[idx]->toString();
    }
    return text + ")";
}
