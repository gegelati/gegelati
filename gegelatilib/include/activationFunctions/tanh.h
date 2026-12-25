#ifndef ACTIVATION_FUNCTION_TANH_H
#define ACTIVATION_FUNCTION_TANH_H

#include <cmath>
#include <type_traits>
#include <vector>

#include "activationFunctions/activationFunction.h"
#include "constraints/numericRange.h"

namespace ActivationFunctions {

    /**
     * \brief Hyperbolic tangent (Tanh) activation function scaling each element to the range [-1, 1].
     * \tparam T Floating-point type used for the calculation.
     */
    template <typename T>
    struct Tanh final : ActivationFunction {
        static_assert(std::is_floating_point_v<T>, "ActivationFunctions::Tanh requires a floating-point type.");

        /**
         * \brief Constructs a Tanh activation function for the given input requirement.
         * \param input The requirement of the input.
         */
        Tanh(const Dimensions::Requirement& input)
            : ActivationFunction({input}, Dimensions::Requirement(input.getDataType(), Constraints::NumericRange<T>::between(static_cast<T>(-1.0), static_cast<T>(1.0)))) {}

        /// \brief Clone current function
        std::unique_ptr<ActivationFunction> cloneUniquePtr() const override {
            return std::make_unique<Tanh<T>>(this->inputs.at(0));
        }

        /**
         * \brief Applies the tanh transformation to each element.
         * \param value The input DataValue.
         * \return A DataValue of the same shape, with each element in the range [-1, 1].
         */
        Data::DataValue execute(const Data::DataValue& value) const override {
            size_t count = value.getType().totalElements();
            auto data = value.getData<T>();
            std::vector<T> values(count);
            for (size_t idx = 0; idx < count; idx++) {
                values[idx] = static_cast<T>(std::tanh(data[idx]));
            }
            return Data::DataValue::array(values, value.getType());
        }

        /// \brief Inherited from ActivationFunction
        void generateCode(std::ostream& out, const std::string& input, const std::string& output) const override {
            const size_t nbElements = this->inputs.at(0).getDataType().totalElements();
            const std::string function = std::is_same_v<T, float> ? "tanhf" : "tanh";
            out << "\tfor (size_t i = 0; i < " << nbElements << "; i++) {\n"
                << "\t\t" << output << "[i] = " << function << "(" << input << "[i]);\n"
                << "\t}\n";
        }

        /// \brief Returns "TanH".
        std::string name() const override {
            return "TanH";
        }
    };
} // namespace ActivationFunctions

#endif // ACTIVATION_FUNCTION_TANH_H
