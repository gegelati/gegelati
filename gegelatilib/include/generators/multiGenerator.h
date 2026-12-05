#ifndef MULTI_GENERATOR_H
#define MULTI_GENERATOR_H

#include <functional>
#include <memory>
#include <stdexcept>
#include <vector>

#include "generators/dataValueGenerator.h"

namespace Generators {

    /**
     * \brief Generator choosing, for each value, one of its generators randomly according to their weights.
     */
    class MultiGenerator : public DataValueGenerator {
        protected:
            /// \brief The generators
            std::vector<std::unique_ptr<const DataValueGenerator>> generators;

            /// \brief Weight of each generator
            std::vector<double> weights;

        public:
            /// \brief Constructor without generator, see addGenerator.
            MultiGenerator() = default;

            /**
             * \brief Constructor with a list of generators, copied, and their weights.
             *
             * \throw std::runtime_error if there is not one weight per generator, or if a weight is negative.
             */
            MultiGenerator(const std::vector<std::reference_wrapper<const DataValueGenerator>>& generators, const std::vector<double>& weights)
                : weights{weights} {
                if(generators.size() != weights.size()) {
                    throw std::runtime_error("MultiGenerator: Generators and weights should have the same size");
                }

                for(size_t idx = 0; idx < generators.size(); idx++) {
                    if(weights.at(idx) < 0.0) {
                        throw std::runtime_error("MultiGenerator: Weights should be positive.");
                    }
                    this->generators.push_back(generators.at(idx).get().cloneUniquePtr());
                }
            }

            /**
             * \brief Add a copy of a generator, with a positive weight.
             *
             * \param[in] generator The generator to add
             * \param[in] weight The weight associated to the generator. default is 1.0
             * \throw std::runtime_error if the weight is negative.
             */
            void addGenerator(const DataValueGenerator& generator, double weight = 1.0);

            /**
             * \brief Randomly select a generator based on the weights.
             *
             * \throw std::runtime_error if there is no generator.
             */
            virtual const DataValueGenerator& sampleGenerator(RNG::RNG& rng) const;

            /// \brief Initialize the value with a generator chosen with sampleGenerator.
            virtual Data::DataValue initialize(RNG::RNG& rng) const override;

            /// \brief Mutate the value with a generator chosen with sampleGenerator.
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const override;

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override;
    };

} // namespace Generators

#endif // MULTI_GENERATOR_H
