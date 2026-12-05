#ifndef INDIVIDUAL_CONSTRAINT_H
#define INDIVIDUAL_CONSTRAINT_H

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "constraints/constraint.h"
#include "dimensions/requirement.h"

namespace Constraints {

    /**
     * \brief Constraint accepting an individual (a std::shared_ptr<const Individual>), executed in place of a value.
     *
     * The individual is accepted if it is valid, if it accepts the given inputs, and if its output satisfies the output constraint.
     * For example, a member of a TPG is an individual using the inputs of the TPG and returning a double, its bid.
     *
     * No generator can be made from it: the individuals come from a given generator, such as IndividualValueGenerator.
     */
    struct IndividualConstraint final : Constraint {
        /// \brief Inputs given to the individual: it must accept them.
        std::vector<Dimensions::Requirement> inputDimensions;
        /// \brief Constraint that the output of the individual must satisfy.
        std::shared_ptr<const Constraint> outputConstraint;

        /**
         * \brief Constructor of the constraint.
         *
         * \param[in] inputDimensions Inputs given to the individual.
         * \param[in] outputConstraint Constraint that the output of the individual must satisfy.
         */
        IndividualConstraint(std::vector<Dimensions::Requirement> inputDimensions, const Constraint& outputConstraint)
            : inputDimensions(std::move(inputDimensions)), outputConstraint(outputConstraint.cloneSharedPtr()) {}

        /// \brief Accepts a valid individual using the inputs, and whose output satisfies the output constraint.
        bool accepts(const Data::DataView& view) const override;

        /**
         * \brief Compatible with an unconstrained consumer, or with an IndividualConstraint of the same inputs and whose output
         * constraint is satisfied by this output constraint.
         */
        bool isCompatibleWith(const Constraint& consumer) const override;

        /// \brief Same inputs and same output constraint.
        bool equals(const Constraint& other) const override;

        /// \brief Creates a shared copy of the constraint.
        std::shared_ptr<const Constraint> cloneSharedPtr() const override;

        /// \brief Returns the inputs and the output constraint, e.g. "individual with inputs (double[4] in unconstrained) and output in ...".
        std::string toString() const override;
    };

} // namespace Constraints

#endif // INDIVIDUAL_CONSTRAINT_H
