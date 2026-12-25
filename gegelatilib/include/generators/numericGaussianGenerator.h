#ifndef NUMERIC_GAUSSIAN_GENERATOR_H
#define NUMERIC_GAUSSIAN_GENERATOR_H

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <type_traits>

#include "generators/numericUniformGenerator.h"

namespace Generators {

    /**
     * \brief Generator of scalars of floating-point type T, created uniformly between two bounds, then mutated by small Gaussian changes.
     *
     * The mutation keeps the current value and adds a random change to it, contrary to NumericUniformGenerator which draws a new value. It allows
     * fine-tuning a value, e.g. the weights of an LGP.
     *
     * It is never used by default, since a constraint only knows the bounds and not the size of the changes. The generator of the genotypes is then
     * built by hand. For an LGP with 8 weights, whose instructions keep their default generator:
     * \code
     * const std::unique_ptr<GraphBased::GenotypeGenerator> naive = lgp->getGenotypeConstraint().makeGenerator();
     * GraphBased::NodeGenerator weights;
     * weights.addGenerator(Generators::NumericGaussianGenerator<double>(-1.0, 1.0, 0.1));
     *
     * std::shared_ptr<GraphBased::GenotypeGenerator> generator = std::make_shared<GraphBased::GenotypeGenerator>();
     * generator->addNodeGenerator(naive->getNodeGeneratorAt(0), naive->getMutationRangeAt(0));
     * generator->addFixRangeNodeGenerator(weights, 8);
     * \endcode
     */
    template <typename T>
    class NumericGaussianGenerator : public NumericUniformGenerator<T> {
        static_assert(std::is_floating_point_v<T>, "NumericGaussianGenerator requires a floating-point type.");

        protected:
            /// \brief Standard deviation of the changes made by a mutation.
            T standardDeviation;

        public:
            /**
             * \brief Constructor for NumericGaussianGenerator.
             *
             * \param[in] min the lower bound of the values.
             * \param[in] max the upper bound of the values.
             * \param[in] standardDeviation the standard deviation of the changes, i.e. their usual size: about two changes out of three are smaller.
             * \throw std::invalid_argument if the standard deviation is not positive.
             */
            NumericGaussianGenerator(T min, T max, T standardDeviation) : NumericUniformGenerator<T>(min, max), standardDeviation{standardDeviation}
            {
                if(!(standardDeviation > 0)) {
                    throw std::invalid_argument("Generators::NumericGaussianGenerator: the standard deviation must be positive");
                }
            }

            /// \brief Add a Gaussian change to the current value. A result out of the bounds is replaced by the nearest bound.
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const override {
                const T mutated = static_cast<T>(rng.getGaussian(currentValue.getScalar<T>(), this->standardDeviation));
                return Data::DataValue::scalar<T>(std::clamp(mutated, this->min, this->max));
            }

            /// \brief Inherited from DataValueGenerator
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override {
                return std::make_unique<NumericGaussianGenerator<T>>(this->min, this->max, this->standardDeviation);
            }
    };

} // namespace Generators

#endif // NUMERIC_GAUSSIAN_GENERATOR_H
