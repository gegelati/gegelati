#ifndef EVOLUTION_CREATE_GENERATOR_STEP_H
#define EVOLUTION_CREATE_GENERATOR_STEP_H

#include <string>
#include <utility>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step creating the naive generator of the genotypes of a representation (see GraphBased::GenotypeGenerator).
     *
     * It must be run at the beginning of the initialization, before the steps using the generator. The generator of a TPG is created by
     * UpdateGeneratorStep instead.
     */
    class CreateGeneratorStep : public Module {
        protected:
            /// Name of the created generator, a GraphBased::GenotypeGenerator.
            std::string generator;

            /// Name of the representation of the genotypes, a component of the data (const Representations::Representation).
            std::string representation;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] generator name of the created generator, a GraphBased::GenotypeGenerator.
             * \param[in] representation name of the representation of the genotypes, stored in the data as a const Representations::Representation.
             * \param[in] name name of the step.
             */
            CreateGeneratorStep(std::string generator, std::string representation, std::string name = "CreateGenerator")
                : Module(std::move(name)), generator{std::move(generator)}, representation{std::move(representation)}
            {
                this->require(this->representation);
                this->provide(this->generator);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the created generator, a GraphBased::GenotypeGenerator.
            const std::string& getGenerator() const { return this->generator; }

            /// Return the name of the representation of the genotypes, a component of the data (const Representations::Representation).
            const std::string& getRepresentation() const { return this->representation; }
    };

}; // namespace Evolution

#endif // EVOLUTION_CREATE_GENERATOR_STEP_H
