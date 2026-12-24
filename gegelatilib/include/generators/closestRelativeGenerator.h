#ifndef CLOSEST_RELATIVE_GENERATOR_H
#define CLOSEST_RELATIVE_GENERATOR_H

#include <memory>
#include <vector>

#include "generators/listUniformGenerator.h"
#include "individual.h"
#include "selection/selector.h"
#include "util/lineage.h"

namespace Generators {

    /**
     * \brief Generator of individuals, sampled from a list, where an individual is mutated into one of its close relatives.
     *
     * A new value is sampled uniformly, as in ListUniformGenerator. A mutated value is chosen by a selector, where the fitness of each
     * individual of the list is the opposite of its distance to the current individual in the lineage.
     */
    class ClosestRelativeGenerator : public ListUniformGenerator<std::shared_ptr<const Individual>> {
        protected:
            /// Family tree giving the distance between the individuals.
            std::shared_ptr<const Util::Lineage> lineage;

            /// Selector choosing the individual replacing a mutated one.
            std::shared_ptr<const Selection::Selector> selector;

        public:
            /**
             * \brief Constructor for ClosestRelativeGenerator.
             *
             * \param[in] individuals the individuals to sample from, all in the lineage.
             * \param[in] lineage family tree of the individuals of the list and of the mutated ones, shared.
             * \param[in] selector selector choosing the individual replacing a mutated one, shared. The closest individuals have the highest
             * fitness.
             */
            ClosestRelativeGenerator(const std::vector<std::shared_ptr<const Individual>>& individuals, std::shared_ptr<const Util::Lineage> lineage,
                                     std::shared_ptr<const Selection::Selector> selector)
                : ListUniformGenerator(individuals), lineage{std::move(lineage)}, selector{std::move(selector)} {}

            /**
             * \brief Return the individual of the list chosen by the selector, from the distances to the current individual.
             *
             * \throw std::out_of_range if the selector does not select any individual (e.g. the list is empty).
             */
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const override;

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override;
    };

} // namespace Generators

#endif // CLOSEST_RELATIVE_GENERATOR_H
