
#ifndef REPRESENTATIONS_REPRESENTATION_H
#define REPRESENTATIONS_REPRESENTATION_H

#include <memory>
#include <vector>
#include <string>
#include <regex>
#include <optional>
#include <functional>
#include "iostream"

#include "graphBased/genotypeConstraint.h"
#include "graphBased/genotype.h"

#include "data/dataValue.h"
#include "dimensions/dimensionFlow.h"
#include "activationFunctions/activationFunction.h"
#include "util/named.h"

 namespace Representations {
    /**
     * \brief Abstract class representing an Representation.
     *
     * Available representations are TPG and LGP.
     */
    class Representation : public Util::Named
    {
      protected:

        /// Color of the representation.
        std::string representationColor = "";

        /// @brief Vector of output functions
        std::vector<std::unique_ptr<ActivationFunctions::ActivationFunction>> outputFunctions;

        /// @brief Dimension flow
        Dimensions::DimensionFlow dimensionFlow;

        /**
         * \brief private method for executing genotype
         */
        virtual Data::DataValue executeGenotype(
          const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const = 0;

        /**
         * \brief Write the C code of executeGenotype. By default, the representation cannot be written in C.
         *
         * The inputs are the pointers in1, in2... (see File::CodeGeneration).
         *
         * \param[in,out] out stream receiving the code.
         * \param[in] genotype genotype written.
         * \param[in] output name of the C pointer (or array) receiving the result.
         * \throw std::runtime_error if the genotype cannot be written in C.
         */
        virtual void generateGenotypeCode(std::ostream& out, const GraphBased::Genotype& genotype, const std::string& output) const;


        /// @brief Constraint of the genotype
        std::unique_ptr<GraphBased::GenotypeConstraint> genotypeConstraint;

        /**
         * \brief define the constraints required of the genotype
         */
        virtual void setGenotypeConstraint() = 0;

      public:

      
        /// Default polymorphic destructor
        virtual ~Representation() = default;
        /// @brief clone pattern 
        virtual std::unique_ptr<Representation> cloneUniquePtr() const;
        /// @brief clone pattern for the specific representation
        virtual std::unique_ptr<Representation> cloneOnlyRepresentation() const = 0;


        /**
         * \brief Main Representation constructor.
         * 
         * \param[in] inputDimensions the dimensions of the input sources.
         * \param[in] outputDimension the dimension of the output.
         * \param[in] representationName name of the representation used.
         * \param[in] representationColor color of the representation used (during .dot files).
         */
        Representation(
            const std::vector<Dimensions::Requirement>& inputDimensions, const Dimensions::Requirement& outputDimension,
            std::string representationName = "Representation", 
            std::string representationColor = "#000000")
               : Util::Named(representationName),
                 representationColor(representationColor), dimensionFlow{inputDimensions} {

                // Add layer
                this->dimensionFlow.addLayer(representationName, inputDimensions, outputDimension);
            };   

        // Disable copying to avoid accidental copies (use references or pointers instead).
        Representation(const Representation&) = delete;
        Representation& operator=(const Representation&) = delete;

        /**
         * \brief Return the color of the representation.
         */
        std::string getRepresentationColor() const { return this->representationColor; }

        /** \brief Adds a typed post-processing function to the representation output. */
        virtual void addOutputFunction(std::unique_ptr<ActivationFunctions::ActivationFunction> function);

        /**
         * \brief Return the current dimension flow
         */
        virtual const Dimensions::DimensionFlow&  getDimensionFlow() const;

        /**
         * \brief print the summary of the dimension flow
         */
        virtual std::string summary() const;

        /**
         * \brief return the genotype constraint of the representation.
         */
        virtual const GraphBased::GenotypeConstraint& getGenotypeConstraint() const;

        /**
         * \brief identified wether the genotype is valid faced to the expected node structure of the representation.
         * 
         * \param[in] genotype genotype controlled.
         */
        virtual bool isValid(const GraphBased::Genotype& genotype) const;

        /**
         * \brief Identifiy the intron nodes in the genotype and set them to intron states.
         * 
         * \param[in] genotype the genotype identified.
         */
        virtual void detectIntronNodes(GraphBased::Genotype& genotype) const {
          /** Default is empty method **/
        };

        /**
         * \brief execute the specified representation, executing the given genotype and the output functions based on the current dataSources
         * 
         * \param[in] genotype Genotype executed
         * \param[in] inputSources input sources on which the individual is executed.
         */
        Data::DataValue execute(
          const GraphBased::Genotype& genotype, const std::vector<Data::DataView>& inputSources) const;

        /**
         * \brief execute the specified representation, executing the given genotype and the output functions based on the current dataSources
         * 
         * \param[in] genotype Genotype executed
         * \param[in] inputSources input sources on which the individual is executed as value.
         */
        Data::DataValue execute(
          const GraphBased::Genotype& genotype, const std::vector<Data::DataValue>& inputSources) const;

        /**
         * \brief Return the C functions needed by the code of the individuals, as complete texts, e.g. "static void TanH(...)\n{...}\n".
         *
         * By default, there is one per output function, in the same order. A representation can add its own ones after them.
         *
         * \throw std::runtime_error if an output function cannot be written in C.
         */
        virtual std::vector<std::string> getCodeFunctions() const;

        /**
         * \brief Write the C code of execute: the body of the function of an individual (see File::CodeGeneration).
         *
         * \param[in,out] out stream receiving the code.
         * \param[in] genotype genotype written, valid for the representation.
         * \param[in] functionNames names in the file of the functions of getCodeFunctions, in the same order. They are called here, not written.
         * \throw std::runtime_error if the representation or the genotype cannot be written in C.
         */
        void generateCode(std::ostream& out, const GraphBased::Genotype& genotype, const std::vector<std::string>& functionNames) const;

    };
}; // namespace Representations

#endif // REPRESENTATIONS_REPRESENTATION_H
