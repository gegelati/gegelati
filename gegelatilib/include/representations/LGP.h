
#ifndef REPRESENTATIONS_LGP_H
#define REPRESENTATIONS_LGP_H

#include <memory>
#include <utility>
#include <vector>

#include "constraints/numericRange.h"
#include "representations/representation.h"
#include "instructions/set.h"

 namespace Representations {

    /**
     * \brief Linear Genetic Programming representation: a genotype is a list of instructions writing in registers.
     *
     * The instructions read the registers, the inputs, and optional weights: scalars held by the genotype in a second group of nodes, one per node.
     * The weights evolve with the instructions, which cannot write them.
     */
    class LGP : public Representation
    {
        protected:

            /// Instruction Set used by the LGP
            Instructions::Set iSet;

            /// Type of the registers output by the LGP (the first registers).
            Data::DataType outputRegistersType;

            /// Type of the registers, the memory written by the instructions during an execution.
            Data::DataType registersType;

            /// Number of weights of each genotype, zero for none.
            size_t nbWeights;

            /// Values that a weight, a double, can take.
            Constraints::NumericRange<double> weightRange;

            /// Type of each source of the operands: the registers, the inputs, then the weights if there are some.
            std::vector<Data::DataType> sourceTypes;

            /**
             * \brief Find the value read by an operand of an instruction. The execution, the detection of the introns and the C code all use it.
             *
             * If the source encoded in the node has no value of the type of the operand, the next source having some is read. The weights are read one by
             * one: they have no value for an array.
             *
             * \param[in] node the node of the instruction.
             * \param[in] idxOperand the index of the operand.
             * \param[in] operandType the type of the operand.
             * \return the index of the source in sourceTypes, and the address of the value in this source.
             */
            std::pair<size_t, size_t> findOperand(const GraphBased::GPNode& node, size_t idxOperand, const Data::DataType& operandType) const;

            /**
             * \brief Return the positions in memory of the elements of a value placed in a source (the registers, an input or the weights).
             *
             * For a source of rank 2 or more, the elements of a sub-array are not contiguous.
             *
             * \param[in] source the type of the source.
             * \param[in] type the type of the value (an operand or an output of an instruction).
             * \param[in] address the address of the value in the source (see Data::DataType::getFittingAddress).
             */
            std::vector<size_t> elementsOf(const Data::DataType& source, const Data::DataType& type, size_t address) const;

            /**
             * \brief execute each node as an instruction line. 
             * 
             * A node is of shape: {a, b, c, d, e, f}.
             *  - "a" is the index of the output register.
             *  - "b" is the index of the executed function.
             *  - "c" is indicates the first input type: 0 for the registers, then one per input source, then the weights if there are some.
             *  - "d" is the index of the first input.
             *  - "e" is indicates the second input type.
             *  - "f" is the index of the second input.
             *
             * The value read by each operand is given by findOperand. Only the declared part of an input is read, if it is larger.
             *
             * \param[in] genotype genotype executed
             * \param[in] inputSources input sources on which the individual is executed.
             */
            virtual Data::DataValue executeGenotype(
                const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const override;

            /**
             * \brief Inherited from Representation: one block of C code per effective instruction, from its print template.
             */
            virtual void generateGenotypeCode(std::ostream& out, const GraphBased::Genotype& genotype, const std::string& output) const override;

            /**
             * \brief Write the C code of an instruction: a block with its operands, then its print template.
             *
             * \param[in,out] out the code.
             * \param[in] node the node of the instruction.
             * \throw std::runtime_error if the instruction has no print template.
             */
            void generateLineCode(std::ostream& out, const GraphBased::GPNode& node) const;

            /**
             * \brief Write the C code of the operands of an instruction, each one in a variable: "op1", "op2"...
             *
             * \param[in,out] out the code.
             * \param[in] node the node of the instruction.
             * \param[in] instruction the instruction.
             * \return the names of the variables.
             */
            std::vector<std::string> generateOperandsCode(std::ostream& out, const GraphBased::GPNode& node, const Instructions::Instruction& instruction) const;

            /**
             * \brief Create the genotype constraint grammar
             */
            virtual void setGenotypeConstraint() override;

            

            /// \brief the minimum number of lines in the representation.
            size_t nbLinesMin;
            /// \brief the maximum number of lines in the representation.
            size_t nbLinesMax;

            /**
             * \brief Define the largest address space reachable by the provided instructions based on the input types.
             */
            void setLargestAddressSpace();

            /// @brief Largest address space of the representation
            size_t largestAddressSpace;
        public:

            /**
             * \brief get a const reference toward the current instruction set.
             */
            const Instructions::Set& getInstructionSet();

            /// @brief clone pattern 
            virtual std::unique_ptr<Representation> cloneOnlyRepresentation() const override;

            /// Inherited from Named, adds the number of lines, of registers, and of weights if there are some.
            virtual std::string getDetails() const override
            {
                return this->getName() + "(" + std::to_string(this->nbLinesMin) + " to " + std::to_string(this->nbLinesMax) + " lines, "
                       + std::to_string(this->registersType.totalElements()) + " registers"
                       + (this->nbWeights > 0 ? ", " + std::to_string(this->nbWeights) + " weights)" : ")");
            }

            /**
             * \brief Main LGP constructor.
             * 
             * \param[in] inputDimensions for the representation
             * \param[in] registersType the register used by the LGP, of type double.
             * \param[in] iSet the Instruction Set used by the LGP.
             * \param[in] outputRegistersType type of the output registers, the output of the LGP, of type double.
             * \param[in] nbLinesMin the minimum number of lines in the representation.
             * \param[in] nbLinesMax the maximum number of lines in the representation.
             * \param[in] representationName name of the representation used.
             * \param[in] representationColor color of the representation in the dot files.
             * \param[in] nbWeights number of weights of each genotype, zero for none.
             * \param[in] weightRange range of the weights, of type double, with both bounds as the weights are drawn in it.
             * \throw std::runtime_error if the registers are not of type double or are fewer than the output registers, or if no instruction can be used.
             */
            LGP(const std::vector<Dimensions::Requirement>& inputDimensions, const Data::DataType& registersType, const Instructions::Set& iSet, const Data::DataType& outputRegistersType, size_t nbLinesMin, size_t nbLinesMax = 0, std::string representationName = "LGP", std::string representationColor = "#922DB4",
                size_t nbWeights = 0, const Constraints::NumericRange<double>& weightRange = Constraints::NumericRange<double>::between(-1.0, 1.0))
                : Representation(
                    inputDimensions, Dimensions::Requirement(outputRegistersType, Constraints::NumericRange<double>::unbounded()), 
                    representationName, representationColor), outputRegistersType{outputRegistersType},
                    registersType{registersType}, nbWeights{nbWeights}, weightRange{weightRange}, nbLinesMin{nbLinesMin}, nbLinesMax{nbLinesMax} {
                if(outputRegistersType.totalElements() > this->registersType.totalElements()) {
                    throw std::runtime_error("LGP::Constructor: Number of outputRegisters cannot be higher than the number of registers");
                }
                if(*registersType.elementType != typeid(double) || *outputRegistersType.elementType != typeid(double)) {
                    throw std::runtime_error("LGP::Constructor: The registers must be of type double");
                }
                if(nbLinesMax == 0) {
                    this->nbLinesMax = nbLinesMin;
                }

                this->sourceTypes.push_back(this->registersType);
                for(const Dimensions::Requirement& req: inputDimensions) {
                    this->sourceTypes.push_back(req.getDataType());
                }
                this->iSet = iSet.filterInstructionSet(this->sourceTypes, this->registersType);
                if(this->iSet.getNbInstructions() == 0) {
                    throw std::runtime_error("LGP:Constructor: No instruction can be used with current inputs");
                }

                if(this->nbWeights > 0) {
                    this->sourceTypes.push_back(Data::DataType::type<double>({this->nbWeights}));
                }

                this->setLargestAddressSpace();
                this->setGenotypeConstraint();
            };

            /**
             * \brief Identify the intron nodes: the nodes that does not write in any registers. A weight is never an intron, even if no instruction reads it: the
             * instructions refer to the weights by their position, and the introns can be removed from an exported genotype.
             */
            void detectIntronNodes(GraphBased::Genotype& genotype) const override;

    };
}; // namespace Representations


#endif // REPRESENTATIONS_LGP_H
