
#ifndef REPRESENTATIONS_LGP_H
#define REPRESENTATIONS_LGP_H

#include <memory>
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

            /// Type of a weight, a scalar, and the values it can take.
            Dimensions::Requirement weightRequirement;

            /**
             * \brief Return the indices of the registers covered by a value placed at an index, as the execution places it.
             *
             * The index is scaled to the positions where the value fits in the registers (Data::DataView::getFittingAddress), and the
             * covered registers follow the layout of the registers: for registers of rank 2 or more, a sub-array is not contiguous.
             *
             * \param[in] type the type of the value (an operand or an output of an instruction).
             * \param[in] index the index encoded in the node.
             */
            std::vector<size_t> registerElementsOf(const Data::DataType& type, size_t index) const;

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
             * If the source has no value of the type of the operand, the next source having some is read.
             * 
             * \param[in] genotype genotype executed
             * \param[in] inputSources input sources on which the individual is executed.
             */
            virtual Data::DataValue executeGenotype(
                const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const override;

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
             * \param[in] weightRequirement type of a weight, a scalar, and its range, with both bounds as the weights are drawn in it.
             * \throw std::runtime_error if the registers are not of type double or are fewer than the output registers, if the weights are not scalars,
             * or if no instruction can be used.
             */
            LGP(const std::vector<Dimensions::Requirement>& inputDimensions, const Data::DataType& registersType, const Instructions::Set& iSet, const Data::DataType& outputRegistersType, size_t nbLinesMin, size_t nbLinesMax = 0, std::string representationName = "LGP", std::string representationColor = "#922DB4",
                size_t nbWeights = 0, const Dimensions::Requirement& weightRequirement = Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-1.0, 1.0)))
                : Representation(
                    inputDimensions, Dimensions::Requirement(outputRegistersType, Constraints::NumericRange<double>::unbounded()), 
                    representationName, representationColor), outputRegistersType{outputRegistersType},
                    registersType{registersType}, nbWeights{nbWeights}, weightRequirement{weightRequirement}, nbLinesMin{nbLinesMin}, nbLinesMax{nbLinesMax} {
                if(outputRegistersType.totalElements() > this->registersType.totalElements()) {
                    throw std::runtime_error("LGP::Constructor: Number of outputRegisters cannot be higher than the number of registers");
                }
                if(*registersType.elementType != typeid(double) || *outputRegistersType.elementType != typeid(double)) {
                    throw std::runtime_error("LGP::Constructor: The registers must be of type double");
                }
                if(weightRequirement.getDataType().rank != 0) {
                    throw std::runtime_error("LGP::Constructor: The weights must be scalars");
                }
                if(nbLinesMax == 0) {
                    this->nbLinesMax = nbLinesMin;
                }

                std::vector<Data::DataType> inputTypes{this->registersType};
                for(const Dimensions::Requirement& req: inputDimensions) {
                    inputTypes.push_back(req.getDataType());
                }
                if(this->nbWeights > 0) {
                    inputTypes.push_back(this->weightRequirement.getDataType());
                }
                this->iSet = iSet.filterInstructionSet(inputTypes, this->registersType);
                if(this->iSet.getNbInstructions() == 0) {
                    throw std::runtime_error("LGP:Constructor: No instruction can be used with current inputs");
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
