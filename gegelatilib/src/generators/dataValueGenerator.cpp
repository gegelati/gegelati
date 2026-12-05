#include "generators/dataValueGenerator.h"

Data::DataValue Generators::DataValueGenerator::mutate(const Data::DataValue&, RNG::RNG& rng) const
{
    return this->initialize(rng);
}
