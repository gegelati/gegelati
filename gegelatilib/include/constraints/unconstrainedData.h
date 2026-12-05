#ifndef UNCONSTRAINED_DATA_H
#define UNCONSTRAINED_DATA_H

#include "constraints/constraint.h"

namespace Constraints {

    /**
     * \brief Constraint accepting every value: the default constraint of a Requirement.
     *
     * As a producer, it is only compatible with another UnconstrainedData, since its values can be anything.
     * No generator can be made from it: a generator must be given.
     */
    struct UnconstrainedData final : Constraint {
        /// \brief Accepts every view.
        bool accepts(const Data::DataView& view) const override;

        /// \brief Compatible only with an unconstrained consumer.
        bool isCompatibleWith(const Constraint& consumer) const override;

        /// \brief Equal only to another unconstrained constraint.
        bool equals(const Constraint& other) const override;

        /// \brief Creates a shared copy of the constraint.
        std::shared_ptr<const Constraint> cloneSharedPtr() const override;

        /// \brief Returns "unconstrained".
        std::string toString() const override;
    };

} // namespace Constraints

#endif // UNCONSTRAINED_DATA_H
