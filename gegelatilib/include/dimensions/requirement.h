#ifndef DATA_REQUIREMENT_H
#define DATA_REQUIREMENT_H

#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "constraints/constraint.h"
#include "constraints/unconstrainedData.h"
#include "data/dataValue.h"
#include "data/dataView.h"

namespace Dimensions {

    /**
     * \brief Describes the shape, element type, and accepted value domain of data.
     *
     * DataType remains a structural descriptor. Requirement composes it with a constraint on the values (UnconstrainedData by
     * default), allowing numeric constraints without imposing comparison operators on arbitrary DataType values.
     */
    class Requirement {
    private:
        /// \brief Structural type required by this requirement.
        Data::DataType dataType;
        /// \brief Value constraint applied after the structural type check.
        std::shared_ptr<const Constraints::Constraint> constraint;

    public:
        /** \brief Constructs an unconstrained requirement with invalid default type metadata. */
        Requirement() : constraint(std::make_shared<const Constraints::UnconstrainedData>()) {}

        /** \brief Creates a requirement with no value constraint.
         * \param[in] dataType Required shape and element type.
         */
        explicit Requirement(Data::DataType dataType)
            : dataType(std::move(dataType)), constraint(std::make_shared<const Constraints::UnconstrainedData>()) {}

        /**
         * \brief Creates a requirement with a value constraint.
         * \param[in] dataType Required shape and element type.
         * \param[in] constraint Constraint that values must satisfy, copied.
         */
        Requirement(Data::DataType dataType, const Constraints::Constraint& constraint)
            : dataType(std::move(dataType)), constraint(constraint.cloneSharedPtr()) {}

        /**
         * \brief Creates a requirement with a value constraint.
         * \param[in] dataType Required shape and element type.
         * \param[in] constraint Constraint that values must satisfy, shared.
         */
        Requirement(Data::DataType dataType, const std::shared_ptr<const Constraints::Constraint>& constraint)
            : dataType(std::move(dataType)), constraint(constraint) {}

        /** \brief Returns the required shape and element type. */
        const Data::DataType& getDataType() const noexcept;

        /**
         * \brief Returns whether a view matches the shape, type, and value constraint.
         * \param[in] view View to validate.
         * \return `true` when the view satisfies this requirement.
         */
        bool accepts(const Data::DataView& view) const;

        /** \brief Checks whether this producer requirement satisfies a consumer requirement. */
        bool isCompatibleWith(const Requirement& consumer) const noexcept;

        /** \brief Compares both structural type and value constraint.
         * \param[in] other Requirement to compare with.
         * \return `true` when both requirements are equivalent.
         */
        bool operator==(const Requirement& other) const noexcept;

        /** \brief Checks whether two requirements differ.
         * \param[in] other Requirement to compare with.
         * \return `true` when the requirements are not equivalent.
         */
        bool operator!=(const Requirement& other) const noexcept;

        /** \brief Returns the value constraint associated with this requirement. */
        const Constraints::Constraint& getConstraint() const noexcept;

        /** \brief Returns a diagnostic string containing the type and constraint. */
        std::string toString() const;

        /** \brief Renders the requirement in a compact model-summary format. */
        std::string summary() const;

        /**
         * \brief Checks that each requirement accepts the view at the same position (and that there are as many views as requirements).
         */
        static bool acceptListViews(const std::vector<Requirement>& requirements, const std::vector<Data::DataView>& views);

        /**
         * \brief Checks that each requirement accepts the value at the same position (and that there are as many values as requirements).
         */
        static bool acceptListValues(const std::vector<Requirement>& requirements, const std::vector<Data::DataValue>& values);
    };

    /// \brief Prints the requirement (see Requirement::toString).
    std::ostream& operator<<(std::ostream& os, const Requirement& requirement);

} // namespace Dimensions

#endif // DATA_REQUIREMENT_H
