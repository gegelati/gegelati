#ifndef CONSTRAINT_H
#define CONSTRAINT_H

#include <memory>
#include <ostream>
#include <string>

#include "data/dataView.h"
#include "generators/dataValueGenerator.h"

/// \brief Namespace containing the constraints on the values of data (e.g. NumericRange), checked on top of their DataType.
namespace Constraints {

    /**
     * \brief Abstract constraint on the values a data can take (e.g. a NumericRange), checked on top of its DataType.
     */
    struct Constraint {
        /// \brief Destroys the constraint through its polymorphic interface.
        virtual ~Constraint() = default;

        /** \brief Checks whether a view satisfies this constraint.
         * \param[in] view View whose value is checked.
         * \return `true` when the view is accepted.
         */
        virtual bool accepts(const Data::DataView& view) const = 0;

        /** \brief Checks whether this producer constraint satisfies a consumer constraint. */
        virtual bool isCompatibleWith(const Constraint& consumer) const = 0;

        /** \brief Compares this constraint with another constraint.
         * \param[in] other Constraint to compare with.
         * \return `true` when both constraints have the same semantics.
         */
        virtual bool equals(const Constraint& other) const = 0;

        /// \brief Creates a shared deep copy of this constraint.
        virtual std::shared_ptr<const Constraint> cloneSharedPtr() const = 0;

        /// \brief Returns a diagnostic description of this constraint.
        virtual std::string toString() const = 0;

        /**
         * \brief Return the naive generator of the constraint: a generator sampling uniformly the values it accepts.
         *
         * \throw std::runtime_error if no generator can be made from the constraint. A better generator must be given then.
         */
        virtual std::unique_ptr<Generators::DataValueGenerator> makeGenerator() const;
    };

    /// \brief Prints the description of the constraint (see Constraint::toString).
    std::ostream& operator<<(std::ostream& os, const Constraint& constraint);

    /// \brief Return true if both constraints are equal (see Constraint::equals).
    bool operator==(const Constraint& a, const Constraint& b);

    /// \brief Return true if the constraints differ (see Constraint::equals).
    bool operator!=(const Constraint& a, const Constraint& b);

} // namespace Constraints

#endif // CONSTRAINT_H
