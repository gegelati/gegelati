#ifndef INDIVIDUAL_VALUE_GENERATOR_H
#define INDIVIDUAL_VALUE_GENERATOR_H

#include <memory>
#include <utility>

#include "generators/dataValueGenerator.h"
#include "graphBased/genotypeGenerator.h"
#include "mutation/mutator.h"
#include "representations/representation.h"

namespace Generators {

    /**
     * \brief Generator of individuals as values of nodes (e.g. the members of a TPG): a new value is a random individual
     * of a representation, and a mutation mutates the genotype of the individual.
     */
    class IndividualValueGenerator : public DataValueGenerator {
        protected:
            /// Representation of the generated individuals
            std::shared_ptr<const Representations::Representation> representation;

            /// Generator used to create and mutate the genotypes
            std::shared_ptr<const GraphBased::GenotypeGenerator> generator;

            /// Mutation engine to mutate the genotypes
            std::shared_ptr<const Mutation::Mutator> mutator;

        public:
            /**
             * \brief Constructor for IndividualValueGenerator.
             *
             * \param[in] representation Representation of the generated individuals.
             * \param[in] mutator Mutation engine creating and mutating their genotypes.
             * \param[in] generator Generator of their genotypes, the naive generator of the constraint of the representation if null.
             */
            IndividualValueGenerator(std::shared_ptr<const Representations::Representation> representation,
                                     std::shared_ptr<const Mutation::Mutator> mutator,
                                     std::shared_ptr<const GraphBased::GenotypeGenerator> generator = nullptr)
                : representation(std::move(representation)), generator{std::move(generator)}, mutator(std::move(mutator))
            {
                if(this->generator == nullptr) {
                    this->generator = this->representation->getGenotypeConstraint().makeGenerator();
                }
            }

            /// \brief Create a random individual of the representation.
            virtual Data::DataValue initialize(RNG::RNG& rng) const override;

            /// \brief Create a new individual whose genotype is a mutated copy of the genotype of the current one.
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const override;

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override;
    };

} // namespace Generators

#endif // INDIVIDUAL_VALUE_GENERATOR_H
