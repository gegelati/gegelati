#ifndef MUTATION_MUTATOR_FACTORY_H
#define MUTATION_MUTATOR_FACTORY_H

#include "file/factory.h"
#include "mutation/mutator.h"

namespace Mutation {

    /**
     * \brief Build the mutators of an evolution file (see File::EvolutionLoader).
     *
     * Default types: PointMutator (pMutateNode, pAddNode = 0, pRemoveNode = 0, pSwapNodes = 0) and
     * NodeTransferMutation (pMutateNode, pAddNode = 0.1, pRemoveNode = 0, pSwapNodes = 0),
     * each with an optional name, the name of its class by default.
     */
    class MutatorFactory : public File::Factory<Mutator> {
      public:
        /// Constructor, with the default types (see registerDefaultTypes).
        MutatorFactory() : Factory("mutator")
        {
            this->registerDefaultTypes();
        }

      private:
        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace Mutation

#endif // MUTATION_MUTATOR_FACTORY_H
