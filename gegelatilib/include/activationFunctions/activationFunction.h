#ifndef ACTIVATION_FUNCTION_H
#define ACTIVATION_FUNCTION_H

#include <memory>
#include <string>
#include <vector>

#include "data/dataValue.h"
#include "dimensions/requirement.h"

/// \brief Namespace containing the activation functions, transforming the output of a representation (e.g. Tanh, ArgMax).
namespace ActivationFunctions {

    /**
     * \brief Abstract activation function: it transforms a DataValue, and gives the requirements of its input and output.
     */
    struct ActivationFunction {
        /// \brief Destroys the function through its polymorphic interface.
        virtual ~ActivationFunction() = default;

        /// \brief The output requirement of the activation function.
        Dimensions::Requirement output;
        /// \brief The list of input requirements of the activation function.
        std::vector<Dimensions::Requirement> inputs;

        /**
         * \brief Constructs an activation function with the given input and output requirements.
         * \param inputs The list of requirements for the inputs.
         * \param output The requirement for the output.
         */
        ActivationFunction(const std::vector<Dimensions::Requirement>& inputs, const Dimensions::Requirement& output)
            : output{output}, inputs{inputs} {}

        /**
         * \brief Clone current function
         */
        virtual std::unique_ptr<ActivationFunction> cloneUniquePtr() const = 0;

        /**
         * \brief Executes the activation function on the given value.
         * \param value The input DataValue to be transformed.
         * \return The resulting DataValue after applying the activation function.
         */
        virtual Data::DataValue execute(const Data::DataValue& value) const = 0;

        /**
         * \brief Returns the output dimension requirement.
         * \return A reference to the output Requirement.
         */
        virtual const Dimensions::Requirement& outputDimension() const;

        /**
         * \brief Returns the input dimension requirements.
         * \return A reference to the list of input Requirements.
         */
        virtual const std::vector<Dimensions::Requirement>& inputDimensions() const;

        /**
         * \brief return the name of the function
         */
        virtual std::string name() const = 0;
    };
} // namespace ActivationFunctions

#endif // ACTIVATION_FUNCTION_H
