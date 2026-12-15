#ifndef REPRODUCTION_REPRODUCER_FACTORY_H
#define REPRODUCTION_REPRODUCER_FACTORY_H

#include "file/factory.h"
#include "reproduction/reproducer.h"

namespace Reproduction {

    /**
     * \brief Build the reproducers of an evolution file (see File::EvolutionLoader).
     *
     * Default type: Replicator, with an optional name, "Replicator" by default.
     */
    class ReproducerFactory : public File::Factory<Reproducer> {
      public:
        /// Constructor, with the default types (see registerDefaultTypes).
        ReproducerFactory() : Factory("reproducer")
        {
            this->registerDefaultTypes();
        }

      private:
        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace Reproduction

#endif // REPRODUCTION_REPRODUCER_FACTORY_H
