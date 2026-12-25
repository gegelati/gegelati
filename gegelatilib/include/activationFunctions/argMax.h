#ifndef ACTIVATION_FUNCTION_ARG_MAX_H
#define ACTIVATION_FUNCTION_ARG_MAX_H

#include <type_traits>

#include "activationFunctions/activationFunction.h"
#include "constraints/numericRange.h"

namespace ActivationFunctions {

    /**
     * \brief ArgMax activation function returning the index of the maximum element (the first one if several are equal).
     *
     * The index is the position of the element in memory: for an array {2, 3}, the element [1][0] has index 3.
     * \tparam T Numeric type of the input data.
     */
    template <typename T>
    struct ArgMax final : ActivationFunction {
        static_assert(std::is_arithmetic_v<T>, "ActivationFunctions::ArgMax requires a numeric type.");

        /**
         * \brief Constructs an ArgMax activation function for the given input requirement.
         * \param input The requirement of the input.
         */
        ArgMax(const Dimensions::Requirement& input)
            : ActivationFunction({input}, Dimensions::Requirement(Data::DataType::type<size_t>(), Constraints::NumericRange<size_t>::between(0, input.getDataType().totalElements() - 1))) {}

        /// \brief Clone current function
        std::unique_ptr<ActivationFunction> cloneUniquePtr() const override {
            return std::make_unique<ArgMax<T>>(this->inputs.at(0));
        }

        /**
         * \brief Finds the index of the maximum element in the input value.
         * \param value The input DataValue.
         * \return A scalar size_t holding the index of the maximum element.
         */
        Data::DataValue execute(const Data::DataValue& value) const override {
            size_t count = value.getType().totalElements();
            auto data = value.getData<T>();
            size_t index = 0;
            T max = data[0];
            for (size_t idx = 1; idx < count; idx++) {
                if (data[idx] > max) {
                    max = data[idx];
                    index = idx;
                }
            }
            return Data::DataValue::scalar<size_t>(index);
        }

        /// \brief Inherited from ActivationFunction
        void generateCode(std::ostream& out, const std::string& input, const std::string& output) const override {
            const size_t nbElements = this->inputs.at(0).getDataType().totalElements();
            out << "\t" << output << "[0] = 0;\n"
                << "\tfor (size_t i = 1; i < " << nbElements << "; i++) {\n"
                << "\t\tif (" << input << "[i] > " << input << "[" << output << "[0]]) { " << output << "[0] = i; }\n"
                << "\t}\n";
        }

        /// \brief Returns "ArgMax".
        std::string name() const override {
            return "ArgMax";
        }
    };
} // namespace ActivationFunctions

#endif // ACTIVATION_FUNCTION_ARG_MAX_H
