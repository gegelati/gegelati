#ifndef INDIVIDUAL_VALUE_ARCHIVE_GENERATOR_H
#define INDIVIDUAL_VALUE_ARCHIVE_GENERATOR_H

#include <memory>
#include <utility>

#include "evaluation/dataset.h"
#include "generators/individualValueGenerator.h"

namespace Generators {

    /**
     * \brief Generator of individuals (e.g. the members of a TPG) whose mutated individuals behave differently, on the
     * inputs of the archive, from all the members whose answers are stored in the archive.
     */
    class IndividualValueArchiveGenerator : public IndividualValueGenerator {
        protected:
            /// Archive on which the individual novelty is measured
            std::shared_ptr<const Evaluation::DataSet> archive;

            /// Maximum number of mutations tried to get different answers
            static constexpr size_t MaxTries = 100;

        public:
            /**
             * \brief Constructor for IndividualValueArchiveGenerator.
             *
             * \param[in] archive Inputs, and for each input the answers of the stored members (a 1D array of doubles).
             * \param[in] representation Representation of the generated individuals.
             * \param[in] mutator Mutation engine creating and mutating their genotypes.
             * \param[in] generator Generator of their genotypes, the naive generator of the constraint of the representation if null.
             */
            IndividualValueArchiveGenerator(std::shared_ptr<const Evaluation::DataSet> archive,
                                            std::shared_ptr<const Representations::Representation> representation,
                                            std::shared_ptr<const Mutation::Mutator> mutator,
                                            std::shared_ptr<const GraphBased::GenotypeGenerator> generator = nullptr)
                : IndividualValueGenerator(std::move(representation), std::move(mutator), std::move(generator)), archive{std::move(archive)} {}

            /**
             * \brief Mutate the individual until its answers on the archive differ from the ones stored in the archive.
             *
             * The last mutated individual is kept if none is different after MaxTries mutations.
             */
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const override;

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override;
    };

} // namespace Generators

#endif // INDIVIDUAL_VALUE_ARCHIVE_GENERATOR_H
