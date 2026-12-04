#ifndef LAMBDA_INSTRUCTION_H
#define LAMBDA_INSTRUCTION_H

#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "instructions/instruction.h"

namespace Instructions {

    /**
     * \brief Instruction that calls a function given by the user.
     *
     * The template parameters are the type of the output, then the type of each operand of the function.
     * An operand can be a scalar or an array of any dimensions.
     *
     * ```
     *   // Scalar output: the function returns the scalar.
     *   auto minus = [](double a, double b) { return a - b; };
     *   LambdaInstruction<double, double, double> instruction(minus);
     *
     *   // Array operand: the function reads it like a normal C++ array.
     *   auto corners = [](const double a[3][3]) { return a[0][0] + a[2][2]; };
     *   LambdaInstruction<double, const double[3][3]> instruction(corners);
     *
     *   // Array output: the function returns a DataValue.
     *   auto twice = [](const double a[2]) { return Data::DataValue::array1d(std::vector<double>{2 * a[0], 2 * a[1]}); };
     *   LambdaInstruction<double[2], const double[2]> instruction(twice);
     * ```
     *
     * \tparam Output Type of the output.
     * \tparam Operands Type of each operand, in the order of the parameters of the function.
     */
    template <typename Output, typename... Operands>
    class LambdaInstruction : public Instruction
    {
        static_assert(std::is_fundamental_v<std::remove_all_extents_t<Output>>,
                      "LambdaInstruction output must contain a fundamental type.");
        static_assert(sizeof...(Operands) > 0, "LambdaInstruction needs at least one operand.");

        /// What the function returns: a DataValue if the output is an array, the scalar itself otherwise.
        using Result = std::conditional_t<std::is_array_v<Output>, Data::DataValue, Output>;

      protected:
        /// The function given by the user.
        std::function<Result(const Operands...)> function;

      public:
        /**
         * \brief Creates an instruction from a function (lambda, std::function, function pointer...).
         *
         * \param[in] function The function to call when the instruction is executed.
         * \param[in] printTemplate (Only with CODE_GENERATION) Template of the generated line of code.
         */
#ifdef CODE_GENERATION
        LambdaInstruction(std::function<Result(const Operands...)> function, const std::string& printTemplate = "")
            : Instruction(printTemplate), function(std::move(function))
#else
        LambdaInstruction(std::function<Result(const Operands...)> function)
            : Instruction(), function(std::move(function))
#endif
        {
            this->outputType = dataTypeOf<Output>();
            this->operandTypes = {dataTypeOf<Operands>()...};
        }

        /// Inherited from Instruction: call the function and return its result.
        Data::DataValue execute(const std::vector<Data::DataView>& args) const override
        {
            if constexpr (std::is_array_v<Output>) {
                return this->callFunction(args, std::index_sequence_for<Operands...>{});
            } else {
                return Data::DataValue::scalar(this->callFunction(args, std::index_sequence_for<Operands...>{}));
            }
        }

        /// Inherited from Instruction: call the function and write its result in destination. A scalar needs no allocation.
        void executeInto(const std::vector<Data::DataView>& args, Data::DataValue& destination, size_t address) const override
        {
            if constexpr (std::is_array_v<Output>) {
                destination.setSubValue(this->callFunction(args, std::index_sequence_for<Operands...>{}), address);
            } else {
                destination.setScalarAt(this->callFunction(args, std::index_sequence_for<Operands...>{}), address);
            }
        }

      private:
        /**
         * \brief Call the function with the operands.
         *
         * `Index` is the list 0, 1, 2... with one number per operand. The line with `...` is repeated for each of
         * them, so for two operands the call is:
         * `function(readOperand<A, 0>(args[0]), readOperand<B, 1>(args[1]))`.
         *
         * \throws std::invalid_argument If the number or the types of the operands are wrong.
         */
        template <size_t... Index>
        Result callFunction(const std::vector<Data::DataView>& args, std::index_sequence<Index...>) const
        {
            if (!this->checkOperandTypes(args)) {
                throw std::invalid_argument("LambdaInstruction: Instruction operand type mismatch.");
            }

            return this->function(
                readOperand<Operands, Index>(args[Index])...
            );
        }

        /**
         * \brief Read an operand as a C++ value of type T, which can be a scalar or an array (e.g. double[3][3]).
         *
         * The elements of a C++ array follow each other in memory. If those of the view do not (window inside bigger
         * data), they are copied.
         *
         * Each thread has its own copy, reused by the next calls. So the function must not execute another
         * LambdaInstruction with the same template parameters: it would overwrite its operands.
         *
         * \tparam T Type of the operand.
         * \tparam Index Position of the operand, so that each operand has its own copy.
         * \param[in] view The operand.
         */
        template <typename T, size_t Index>
        static const T& readOperand(const Data::DataView& view)
        {
            if constexpr (std::is_array_v<T>) {
                // The elements follow each other in memory: read them directly.
                if (view.getType().isContiguous()) {
                    return *static_cast<const T*>(view.getPtr());
                }

                // Otherwise, copy them into an array that is reused by the next calls.
                using Array = std::remove_const_t<T>;
                thread_local Array copy;
                view.copyTo<std::remove_all_extents_t<Array>>(&copy);
                return copy;
            } else {
                return view.getScalar<T>();
            }
        }

        /**
         * \brief DataType of a C++ type: `double[2][3]` gives a DataType of double with the dimensions {2, 3}.
         *
         * Each call removes the first dimension of the array and adds it to the list, until only the element type is left.
         */
        template <typename T>
        static Data::DataType dataTypeOf(std::vector<size_t> dimensions = {})
        {
            if constexpr (std::is_array_v<T>) {
                dimensions.push_back(std::extent_v<T>);
                return dataTypeOf<std::remove_extent_t<T>>(dimensions);
            } else {
                return Data::DataType::type<T>(dimensions);
            }
        }
    };

} // namespace Instructions

#endif
