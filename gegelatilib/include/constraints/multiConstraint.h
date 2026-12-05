#ifndef MULTI_CONSTRAINT_H
#define MULTI_CONSTRAINT_H

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "constraints/constraint.h"

namespace Constraints {

    /**
     * \brief Constraint accepting the values accepted by one of its constraints.
     *
     * For example, a destination of a TPG is either an action (a NumericRange) or another TPG (an IndividualConstraint).
     *
     * Compatibility:
     * - as a producer, it is compatible with a consumer if each of its constraints is;
     * - as a consumer, it is only compatible with another MultiConstraint, if each constraint of the producer is compatible with one of
     *   its constraints. Other constraints are not compatible with it, as they only know their own type.
     *
     * No generator can be made from it: a generator must be given.
     */
    struct MultiConstraint final : Constraint {
        /// \brief The constraints, one of them must accept a value.
        std::vector<std::shared_ptr<const Constraint>> constraints;

        /**
         * \brief Constructor of the constraint.
         *
         * \param[in] constraints The constraints, one of them must accept a value.
         * \throw std::invalid_argument if there is no constraint.
         */
        explicit MultiConstraint(std::vector<std::shared_ptr<const Constraint>> constraints)
            : constraints(std::move(constraints)) {
            if(this->constraints.empty()) {
                throw std::invalid_argument("Constraints::MultiConstraint: at least one constraint is needed.");
            }
        }

        /// \brief Accepts a view accepted by one of the constraints.
        bool accepts(const Data::DataView& view) const override;

        /// \brief Compatible if each constraint is compatible with the consumer, or with one of the constraints of a MultiConstraint consumer.
        bool isCompatibleWith(const Constraint& consumer) const override;

        /// \brief Same constraints, in the same order.
        bool equals(const Constraint& other) const override;

        /// \brief Creates a shared copy of the constraint. The constraints are constant, so they are shared by the copy.
        std::shared_ptr<const Constraint> cloneSharedPtr() const override;

        /// \brief Returns the constraints, e.g. "one of (a, b)".
        std::string toString() const override;
    };

} // namespace Constraints

#endif // MULTI_CONSTRAINT_H
