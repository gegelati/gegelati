/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019 - 2020)
 * Nicolas Sourbier <nsourbie@insa-rennes.fr> (2019 - 2020)
 * Quentin Vacher <qvacher@insa-rennes.fr> (2025)
 * Thomas Bourgoin <tbourgoi@insa-rennes.fr> (2021)
 *
 * GEGELATI is an open-source reinforcement learning framework for training
 * artificial intelligence based on Tangled Program Graphs (TPGs).
 *
 * This software is governed by the CeCILL-C license under French law and
 * abiding by the rules of distribution of free software. You can use,
 * modify and/ or redistribute the software under the terms of the CeCILL-C
 * license as circulated by CEA, CNRS and INRIA at the following URL
 * "http://www.cecill.info".
 *
 * As a counterpart to the access to the source code and rights to copy,
 * modify and redistribute granted by the license, users are provided only
 * with a limited warranty and the software's author, the holder of the
 * economic rights, and the successive licensors have only limited
 * liability.
 *
 * In this respect, the user's attention is drawn to the risks associated
 * with loading, using, modifying and/or developing or reproducing the
 * software by the user in light of its specific status of free software,
 * that may mean that it is complicated to manipulate, and that also
 * therefore means that it is reserved for developers and experienced
 * professionals having in-depth computer knowledge. Users are therefore
 * encouraged to load and test the software's suitability as regards their
 * requirements in conditions enabling the security of their systems and/or
 * data to be ensured and, more generally, to use and operate it in the
 * same conditions as regards security.
 *
 * The fact that you are presently reading this means that you have had
 * knowledge of the CeCILL-C license and that you accept its terms.
 */

#ifndef INSTRUCTION_H
#define INSTRUCTION_H

#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

#include "data/dataValue.h"

namespace Instructions {
    /**
     * \brief This abstract class is the base class for any instruction to be
     * used in a program (e.g. the lines of an LGP).
     *
     * An Instruction declares a list of operands it needs to be executed.
     * This information is used to fetch the required operands from
     * the lines of a program, and to ensure the compatibility of the type of the
     * fetched operands with the instruction before executing it.
     */
    class Instruction
    {

      public:
        /// Default virtual destructor for polyphormism.
        virtual ~Instruction() = default;

        /**
         * \brief Get the list of operand types needed by the Instruction.
         *
         * \return a const reference on the list of operand DataType of the
         * Instruction.
         */
        const std::vector<Data::DataType>&
          getOperandTypes() const;

        /**
         * \brief Get the type output by the instruction.
         */
        const Data::DataType getOutputType() const;

        /**
         * \brief Get the number of operands required to execute the
         * Instruction.
         *
         * \return an unsigned int value corresponding to the number of operands
         * required by the Instruction.
         */
        unsigned int getNbOperands() const;

        /**
         * \brief Check if a given vector contains elements whose types
         * corresponds to the types of the Instruction operands.
         *
         * \param[in] arguments the operands, as views.
         */
        virtual bool checkOperandTypes(
          const std::vector<Data::DataView>& arguments) const;

        /**
         * \brief Execute the Instruction for the given arguments.
         *
         * Derived class should implement their own behavior for this method. In
         * case of invalid arguments (type or number), this method throws
         * std::invalid_argument.
         *
         * \param[in] args the vector of typed, borrowed DataView operands.
         * \return an owning typed DataValue result.
         */
        virtual Data::DataValue execute(
            const std::vector<Data::DataView>& args) const = 0;

        /**
         * \brief Execute the Instruction and write its result directly into a
         * sub-region of an existing DataValue.
         *
         * This lets a Representation (e.g. LGP) own and reuse its storage
         * instead of having a temporary DataValue allocated per execution.
         * The default implementation executes then copies with setSubValue;
         * derived classes may override it with an allocation-free version.
         *
         * \param[in] args the vector of typed, borrowed DataView operands.
         * \param[in,out] destination the DataValue to write into.
         * \param[in] address the element address in destination.
         */
        virtual void executeInto(const std::vector<Data::DataView>& args,
                                 Data::DataValue& destination,
                                 size_t address) const
        {
            destination.setSubValue(this->execute(args), address);
        }


        /**
         * \brief Return a boolean indicating is the instruction can support the types as input (Each operand can support at least one type for at least one address).
         */
        bool handleInputTypes(const std::vector<Data::DataType>& types) const;
        /**
         * \brief Return a boolean indicating is the instruction can support the type as output (at least one address index).
         */
        bool handleOutputType(const Data::DataType& type) const;

        /**
         * \brief Return true if the instruction has a print template, needed to generate its C code.
         */
        bool isPrintable() const;

        /**
         * \brief Return the print template of the instruction, empty if it has none.
         */
        const std::string& getPrintTemplate() const;

        /**
         * \brief Return the C code of the instruction: its print template, with the names of the variables.
         *
         * \param[in] result the C variable replacing $0, receiving the result.
         * \param[in] operands the C variables replacing $1, $2..., one per operand.
         * \throw std::runtime_error if the instruction has no print template, or if the template uses an operand that does not exist.
         */
        std::string generateCode(const std::string& result, const std::vector<std::string>& operands) const;

      protected:
        /**
         * \brief Protected constructor to force the class abstract nature. The derived class sets the types of the operands and of the output.
         *
         * \param[in] printTemplate the C code of the instruction, see printTemplate.
         */
        explicit Instruction(std::string printTemplate = "") : printTemplate{std::move(printTemplate)} {}

        /**
         * \brief C code of the instruction, only used to generate C code (see File::CodeGeneration). Empty if it cannot be generated.
         *
         * $0 is the result, $1 the first operand, $2 the second one... For example "$0 = $1 + $2;", or "$0 = $1[0][0] + $1[2][2];" for an
         * operand of type double[3][3]. If the result is an array, the code writes its elements: "$0[0] = $1; $0[1] = $2;".
         */
        std::string printTemplate;

        /**
         * \brief List of the types of the operands needed to execute the
         * instruction.
         */
        std::vector<Data::DataType> operandTypes;

        /**
         * Type of the outputed value when executed.
         */
        Data::DataType outputType;
    };

} // namespace Instructions
#endif
