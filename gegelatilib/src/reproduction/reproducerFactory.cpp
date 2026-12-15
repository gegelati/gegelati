#include "reproduction/reproducerFactory.h"

#include "reproduction/replicator.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void Reproduction::ReproducerFactory::registerDefaultTypes()
{
    this->add("Replicator", [](File::JsonParameters& parameters) {
        return std::make_unique<Replicator>(parameters.getString("name", "Replicator"));
    });
}
