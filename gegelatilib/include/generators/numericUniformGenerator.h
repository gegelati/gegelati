#ifndef NUMERIC_UNIFORM_GENERATOR_H
#define NUMERIC_UNIFORM_GENERATOR_H

#include "generators/dataValueGenerator.h"

namespace Generators {

    /**
     * \brief Generator of scalars of numeric type T, sampled uniformly between a minimum and a maximum (both included).
     */
    template <typename T>
    class NumericUniformGenerator : public DataValueGenerator {
        protected:
            /// \brief Lowest value generated.
            T min;
            /// \brief Highest value generated.
            T max;

        public:
            /**
             * \brief Constructor for NumericUniformGenerator.
             *
             * \param[in] min the lower bound for the generated values.
             * \param[in] max the upper bound for the generated values.
             */
            NumericUniformGenerator(T min, T max) : min(min), max(max) {}

            /**
             * \brief Sample a scalar of type T between the bounds.
             */
            virtual Data::DataValue initialize(RNG::RNG& rng) const override {
                return Data::DataValue::scalar<T>(rng.uniformSample<T>(this->min, this->max));
            }

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override {
                return std::make_unique<NumericUniformGenerator<T>>(this->min, this->max);
            }
    };

} // namespace Generators

#endif // NUMERIC_UNIFORM_GENERATOR_H
