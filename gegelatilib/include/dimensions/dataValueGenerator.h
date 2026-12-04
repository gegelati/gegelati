#ifndef DATA_VALUE_GENERATOR_H
#define DATA_VALUE_GENERATOR_H

#include <numeric>
#include "data/dataValue.h"

#include "rng/rng.h"

namespace Dimensions {
    /**
     * \brief Abstract class representing a DataValueGenerator.
     * 
     * Contains the pure virtual method initialize, creating a new value, and mutate, changing an existing one.
     */
    class DataValueGenerator {

        public:
            /// Default destructor for polymorphism
            virtual ~DataValueGenerator() = default;

            /**
             * \brief Initialize a value for a newly-created node.
             */
            virtual Data::DataValue initialize(RNG::RNG& rng) const = 0;

            /**
             * \brief Mutate an existing value.
             *
             * By default, a new value is initialized (see initialize).
             */
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const {
                return this->initialize(rng);
            }

            /**
             * \brief dupplicate the current DataValueGenerator as a unique pointer
             */
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const = 0;
    };

    /**
     * \brief Class generating a DataValue of numeric type T sampled uniformly within a specified range.
     */
    template <typename T>
    class NumericUniformGenerator : public DataValueGenerator {
        private:
            T min;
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
             * \brief Sample method creating a DataValue of type T within the specified range.
             */
            virtual Data::DataValue initialize(RNG::RNG& rng) const override {
                return Data::DataValue::scalar<T>(rng.uniformSample<T>(this->min, this->max));
            }

            /// @brief Inherrit from DataValueGenerator class 
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override {
                return std::make_unique<NumericUniformGenerator<T>>(this->min, this->max);
            }
    };

    /**
     * \brief class generating a DataValue of any type T sampled uniformly from a list of possible values.
     * 
     * All values must have the same type T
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
             * \brief Sample method creating a DataValue of type T from the list of possible values.
             */
            virtual Data::DataValue initialize(RNG::RNG& rng) const override {
                if(this->values.size() == 0) {
                    throw std::runtime_error("Dimensions::ListUniformGenerator::initialize: Sampling value failed because the vector is empty.");
                }
                return Data::DataValue::scalar<T>(this->values[rng.uniformSample<size_t>(0, this->values.size() - 1)]);
            }

            /// @brief Inherrit from DataValueGenerator class 
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override {
                return std::make_unique<ListUniformGenerator<T>>(this->values);
            }
    };

    /**
     * \brief Class storing multiple DataValueGenerator stored as unique pointer, alongside a weight.
     * 
     * The sample chooses a dataValueGenerator based on the weights and sample from it.
     */
    class MultiGenerator : public DataValueGenerator {
        protected: 
            /// \brief vector of the generators
            std::vector<std::unique_ptr<const DataValueGenerator>> generators;

            /// \brief weights of generators
            std::vector<double> weights;

        public:

            /// @brief Default empty constructor
            MultiGenerator() = default;

            /**
             * \brief constructor with predefined list of generators and weights
             */
            MultiGenerator(const std::vector<std::reference_wrapper<const DataValueGenerator>>& generators, const std::vector<double>& weights) : weights{weights} {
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
             * \brief Add a generator to the list of generators alongside a positive weight.
             * 
             * \param[in] generator The generator to add
             * \param[in] weight The weight associated to the generator. default is 1.0
             */
            void addGenerator(const DataValueGenerator& generator, double weight = 1.0) {
                if(weight < 0) {
                    throw std::runtime_error("MultiGenerator:addGenerator: Weight should be positive.");  
                }
                this->generators.push_back(generator.cloneUniquePtr());
                this->weights.push_back(weight);
            }

            /**
             * \brief randomly select a generator based on the weights.
             *
             * \throw std::runtime_error if there is no generator.
             */
            virtual const DataValueGenerator& sampleGenerator(RNG::RNG& rng) const {
                if(this->generators.empty()) {
                    throw std::runtime_error("MultiGenerator::sampleGenerator: there is no generator to sample from.");
                }

                const double totalWeight = std::accumulate(this->weights.begin(), this->weights.end(), 0.0);

                const double randomValue =
                    rng.uniformSample<double>(0.0, totalWeight);

                size_t index = 0;
                double cumulativeWeight = this->weights.at(0);
                while(cumulativeWeight <= randomValue && index < this->generators.size() - 1) {
                    index++;
                    cumulativeWeight += this->weights.at(index);
                }
                return *this->generators.at(index);
            }


            /**
             * \brief Sample a value by randomly selecting a generator based on the weights.
             */
            virtual Data::DataValue initialize(RNG::RNG& rng) const override {
                return this->sampleGenerator(rng).initialize(rng);
            }


            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const override {
                return this->sampleGenerator(rng).mutate(currentValue, rng);
            }
            
            /// @brief Inherrit from DataValueGenerator class 
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const override {
                std::unique_ptr<MultiGenerator> clone = std::make_unique<MultiGenerator>();
                for(size_t idx = 0; idx < this->generators.size(); idx++) {
                    clone->addGenerator(*this->generators.at(idx), this->weights.at(idx));
                }
                return std::move(clone);
            }
    };
};

#endif // DATA_VALUE_GENERATOR_H