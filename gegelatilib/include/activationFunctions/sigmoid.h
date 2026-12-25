#ifndef ACTIVATION_FUNCTION_SIGMOID_H
#define ACTIVATION_FUNCTION_SIGMOID_H

#include <cmath>
#include <type_traits>
#include <vector>

#include "activationFunctions/activationFunction.h"
#include "constraints/numericRange.h"
#include "util/nativeType.h"

namespace ActivationFunctions {

    /**
     * \brief Logistic (Sigmoid) activation function scaling each element to the range [0, 1].
     * \tparam T Floating-point type used for the calculation.
     */
    template <typename T>
    struct Sigmoid final : ActivationFunction {
        static_assert(std::is_floating_point_v<T>, "ActivationFunctions::Sigmoid requires a floating-point type.");

        /**
         * \brief Constructs a Sigmoid activation function for the given input requirement.
         * \param input The requirement of the input.
         */
        Sigmoid(const Dimensions::Requirement& input)
            : ActivationFunction({input}, Dimensions::Requirement(input.getDataType(), Constraints::NumericRange<T>::between(static_cast<T>(0.0), static_cast<T>(1.0)))) {}

        /// \brief Clone current function
        std::unique_ptr<ActivationFunction> cloneUniquePtr() const override {
            return std::make_unique<Sigmoid<T>>(this->inputs.at(0));
        }

        /**
         * \brief Applies the logistic transformation 1 / (1 + exp(-x)) to each element.
         * \param value The input DataValue.
         * \return A DataValue of the same shape, with each element in the range [0, 1].
         */
        Data::DataValue execute(const Data::DataValue& value) const override {
            size_t count = value.getType().totalElements();
            auto data = value.getData<T>();
            std::vector<T> values(count);
            for (size_t idx = 0; idx < count; idx++) {
                // Two branches avoid overflowing exp() for large magnitudes.
                const T x = data[idx];
                if (x >= static_cast<T>(0.0)) {
                    values[idx] = static_cast<T>(1.0) / (static_cast<T>(1.0) + std::exp(-x));
                } else {
                    const T e = std::exp(x);
                    values[idx] = e / (static_cast<T>(1.0) + e);
                }
            }
            return Data::DataValue::array(values, value.getType());
        }

        /// \brief Inherited from ActivationFunction
        void generateCode(std::ostream& out, const std::string& input, const std::string& output) const override {
            const size_t nbElements = this->inputs.at(0).getDataType().totalElements();
            const std::string type = Util::NativeType::get(this->inputs.at(0).getDataType()).name;
            const std::string function = std::is_same_v<T, float> ? "expf" : "exp";
            out << "\tfor (size_t i = 0; i < " << nbElements << "; i++) {\n"
                << "\t\tconst " << type << " x = " << input << "[i];\n"
                << "\t\tconst " << type << " e = " << function << "(x >= 0 ? -x : x);\n"
                << "\t\t" << output << "[i] = (x >= 0) ? 1 / (1 + e) : e / (1 + e);\n"
                << "\t}\n";
        }

        /// \brief Returns "Sigmoid".
        std::string name() const override {
            return "Sigmoid";
        }
    };
} // namespace ActivationFunctions

#endif // ACTIVATION_FUNCTION_SIGMOID_H
