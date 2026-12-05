#ifndef DATA_VALUE_GENERATOR_H
#define DATA_VALUE_GENERATOR_H

#include <memory>

#include "data/dataValue.h"
#include "rng/rng.h"

/// \brief Namespace containing the generators, creating and mutating the values of nodes (e.g. NumericUniformGenerator).
namespace Generators {

    /**
     * \brief Abstract generator of the values of a node: initialize creates a new value, and mutate changes an existing one.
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
            virtual Data::DataValue mutate(const Data::DataValue& currentValue, RNG::RNG& rng) const;

            /**
             * \brief Duplicate the current DataValueGenerator as a unique pointer
             */
            virtual std::unique_ptr<DataValueGenerator> cloneUniquePtr() const = 0;
    };

} // namespace Generators

#endif // DATA_VALUE_GENERATOR_H
