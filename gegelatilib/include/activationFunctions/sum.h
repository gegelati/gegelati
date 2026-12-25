#ifndef ACTIVATION_FUNCTION_SUM_H
#define ACTIVATION_FUNCTION_SUM_H

#include <algorithm>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "activationFunctions/activationFunction.h"
#include "constraints/numericRange.h"

namespace ActivationFunctions {

    /**
     * \brief Sum reduction over specified axes, or over all elements.
     *
     * An empty axes list performs a global sum and returns a scalar.
     * Otherwise, the specified axes are removed from the output shape.
     *
     * Examples:
     * - Shape {28, 28}, axes {}    -> scalar
     * - Shape {28, 28}, axes {1}   -> {28}
     * - Shape {8, 28, 28}, axes {1, 2} -> {8}
     * - Shape {8, 28, 28}, axes {2} -> {8, 28}
     *
     * \tparam T Arithmetic element type used for input and output.
     */
    template <typename T>
    struct Sum final : ActivationFunction {
        static_assert(std::is_arithmetic_v<T>, "ActivationFunctions::Sum requires a numeric type.");

    private:
        /// \brief Axes reduced by the sum, empty for a global sum.
        std::vector<size_t> axes;

        /**
         * \brief Computes the output DataType and validates the reduction axes.
         *
         * \throw std::invalid_argument if the element type is not T, or if an axis is out of the rank or given twice.
         */
        static Data::DataType makeOutputType(const Data::DataType& inputType, const std::vector<size_t>& axes)
        {
            if (!inputType.elementType || *inputType.elementType != typeid(T)) {
                throw std::invalid_argument("ActivationFunctions::Sum: input element type must match T.");
            }

            const size_t rank = inputType.rank;

            // An empty axes list means global reduction.
            if (axes.empty()) {
                return Data::DataType::type<T>();
            }

            std::vector<bool> reduced(rank, false);
            for (size_t axis : axes) {
                if (axis >= rank) {
                    throw std::invalid_argument("ActivationFunctions::Sum: axis " + std::to_string(axis) + " is outside the input rank " + std::to_string(rank) + ".");
                }
                if (reduced[axis]) {
                    throw std::invalid_argument("ActivationFunctions::Sum: duplicate reduction axis " + std::to_string(axis) + ".");
                }
                reduced[axis] = true;
            }

            // Keep the dimensions of the axes that are not reduced.
            std::vector<size_t> dimensions;
            for (size_t axis = 0; axis < rank; axis++) {
                if (!reduced[axis]) {
                    dimensions.push_back(inputType.dimensions[axis]);
                }
            }
            return Data::DataType::type<T>(dimensions);
        }

        /**
         * \brief Return a type with the shape of the input, but giving positions in the output.
         *
         * Moving along a reduced axis does not move in the output (stride of 0), so all the elements of this axis are added together.
         */
        Data::DataType makePositions(const Data::DataType& inputType, const Data::DataType& outputType) const {
            Data::DataType positions = inputType;
            size_t outputAxis = 0;
            for (size_t axis = 0; axis < inputType.rank; axis++) {
                const bool isReduced = this->axes.empty() || std::find(this->axes.begin(), this->axes.end(), axis) != this->axes.end();
                if (isReduced) {
                    positions.strides[axis] = 0;
                } else {
                    positions.strides[axis] = outputType.strides[outputAxis];
                    outputAxis++;
                }
            }
            return positions;
        }

    public:
        /**
         * \brief Constructs a sum reduction.
         *
         * \param input Input requirement.
         * \param axes Axes to reduce. Empty means global sum.
         */
        explicit Sum(const Dimensions::Requirement& input, std::vector<size_t> axes = {})
            : ActivationFunction({input}, Dimensions::Requirement(makeOutputType(input.getDataType(), axes), Constraints::NumericRange<T>::unbounded())),
              axes(std::move(axes)) {}

        /// \brief Clones this reduction, preserving its axes and input requirement.
        std::unique_ptr<ActivationFunction> cloneUniquePtr() const override {
            return std::make_unique<Sum<T>>(this->inputs.at(0), this->axes);
        }

        /// \brief Returns "Sum".
        std::string name() const override {
            return "Sum";
        }

        /// \brief Executes the reduction and returns an owning DataValue.
        Data::DataValue execute(const Data::DataValue& value) const override {
            const Data::DataType& inputType = value.getType();
            const Data::DataType outputType = makeOutputType(inputType, this->axes);
            const Data::DataType positions = this->makePositions(inputType, outputType);

            const std::shared_ptr<const T[]> elements = value.getData<T>();
            std::vector<T> result(outputType.totalElements(), T{});
            for (size_t i = 0; i < inputType.totalElements(); i++) {
                result[positions.offsetOf(i)] += elements[i];
            }
            return Data::DataValue::array(result, outputType);
        }

        /// \brief Inherited from ActivationFunction
        void generateCode(std::ostream& out, const std::string& input, const std::string& output) const override {
            const Data::DataType& inputType = this->inputs.at(0).getDataType();
            const Data::DataType& outputType = this->output.getDataType();
            const Data::DataType positions = this->makePositions(inputType, outputType);

            out << "\tfor (size_t i = 0; i < " << outputType.totalElements() << "; i++) {\n"
                << "\t\t" << output << "[i] = 0;\n"
                << "\t}\n";
            for (size_t i = 0; i < inputType.totalElements(); i++) {
                out << "\t" << output << "[" << positions.offsetOf(i) << "] += " << input << "[" << i << "];\n";
            }
        }
    };
} // namespace ActivationFunctions

#endif // ACTIVATION_FUNCTION_SUM_H
