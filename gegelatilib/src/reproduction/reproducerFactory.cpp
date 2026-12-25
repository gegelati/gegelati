#include "reproduction/reproducerFactory.h"

#include "reproduction/crossover.h"
#include "reproduction/replicator.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void Reproduction::ReproducerFactory::registerDefaultTypes()
{
    this->add<Replicator>("Replicator",
        [](File::Parameters& parameters) {
            return std::make_unique<Replicator>(parameters.getString("name", "Replicator"));
        },
        [](const Replicator&, File::ExportedSettings&) {});
    this->add<Crossover>("Crossover",
        [](File::Parameters& parameters) {
            return std::make_unique<Crossover>(parameters.getSize("nbPoints", 1), parameters.getDouble("proportion", 1.0),
                                               parameters.getBool("mating", true), parameters.getString("name", "Crossover"));
        },
        [](const Crossover& crossover, File::ExportedSettings& settings) {
            settings.set("nbPoints", crossover.getNbPoints());
            settings.set("proportion", crossover.getProportion());
            settings.set("mating", crossover.isMating());
        });
}
