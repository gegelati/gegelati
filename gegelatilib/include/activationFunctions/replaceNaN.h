#ifndef ACTIVATION_FUNCTION_REPLACE_NAN_H
#define ACTIVATION_FUNCTION_REPLACE_NAN_H

#include <cmath>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "activationFunctions/activationFunction.h"

namespace ActivationFunctions {

    /**
     * \brief Activation function replacing each NaN element by a given value, the other elements being kept.
     *
     * The output has the requirement of the input. For example, added before a Tanh, the NaN elements of the registers become
     * tanh(replacement) instead of NaN.
     * \tparam T Floating-point type of the elements.
     */
    template <typename T>
    struct ReplaceNaN final : ActivationFunction {
        static_assert(std::is_floating_point_v<T>, "ActivationFunctions::ReplaceNaN requires a floating-point type.");

        /// Value replacing the NaN elements.
        const T replacement;

        /**
         * \brief Constructs a ReplaceNaN activation function for the given input requirement.
         * \param input The requirement of the input.
         * \param replacement The value replacing the NaN elements.
         */
        ReplaceNaN(const Dimensions::Requirement& input, T replacement)
            : ActivationFunction({input}, input), replacement{replacement} {}

        /// \brief Clone current function
        std::unique_ptr<ActivationFunction> cloneUniquePtr() const override {
            return std::make_unique<ReplaceNaN<T>>(this->inputs.at(0), this->replacement);
        }

        /**
         * \brief Replaces each NaN element by the replacement value.
         * \param value The input DataValue.
         * \return A DataValue of the same shape, without NaN.
         */
        Data::DataValue execute(const Data::DataValue& value) const override {
            size_t count = value.getType().totalElements();
            auto data = value.getData<T>();
            std::vector<T> values(count);
            for (size_t idx = 0; idx < count; idx++) {
                values[idx] = std::isnan(data[idx]) ? this->replacement : static_cast<T>(data[idx]);
            }
            return Data::DataValue::array(values, value.getType());
        }

        /// \brief Inherited from ActivationFunction. Throws if the replacement is NaN or infinite: it cannot be written in C.
        void generateCode(std::ostream& out, const std::string& input, const std::string& output) const override {
            if (!std::isfinite(this->replacement)) {
                throw std::runtime_error("ActivationFunctions::ReplaceNaN::generateCode: the replacement must be finite to be written in C.");
            }
            const size_t nbElements = this->inputs.at(0).getDataType().totalElements();
            out << "\tfor (size_t i = 0; i < " << nbElements << "; i++) {\n"
                << "\t\t" << output << "[i] = isnan(" << input << "[i]) ? " << this->replacement << " : " << input << "[i];\n"
                << "\t}\n";
        }

        /// \brief Returns "ReplaceNaN".
        std::string name() const override {
            return "ReplaceNaN";
        }
    };
} // namespace ActivationFunctions

#endif // ACTIVATION_FUNCTION_REPLACE_NAN_H
