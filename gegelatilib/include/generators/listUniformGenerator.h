#ifndef LIST_UNIFORM_GENERATOR_H
#define LIST_UNIFORM_GENERATOR_H

#include <stdexcept>
#include <vector>

#include "generators/dataValueGenerator.h"

namespace Generators {

    /**
     * \brief Generator of scalars of any type T, sampled uniformly from a list of possible values.
     */
    template <typename T>
    class ListUniformGenerator : public DataValueGenerator {
        protected:
            /// \brief Possible values to sample, copied so the generator can be kept after the list given
            std::vector<T> values;

        public:
            /**
             * \brief Constructor for ListUniformGenerator.
             *
             * \param[in] values the possible values to sample from, copied.
             */
            ListUniformGenerator(const std::vector<T>& values) : values(values) {}

            /**
             * \brief Sample one of the values of the list.
             *
             * \throw std::runtime_error if the list is empty.
             */
            virtual Data::DataValue initialize(RNG::RNG& rng) const override {
                if(this->values.size() == 0) {
                    throw std::runtime_error("Generators::ListUniformGenerator::initialize: Sampling value failed because the vector is empty.");
                }
                return Data::DataValue::scalar<T>(this->values[rng.uniformSample<size_t>(0, this->values.size() - 1)]);
            }

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override {
                return std::make_unique<ListUniformGenerator<T>>(this->values);
            }
    };

} // namespace Generators

#endif // LIST_UNIFORM_GENERATOR_H
