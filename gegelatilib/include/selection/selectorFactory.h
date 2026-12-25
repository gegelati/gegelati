#ifndef SELECTION_SELECTOR_FACTORY_H
#define SELECTION_SELECTOR_FACTORY_H

#include "file/factory.h"
#include "selection/selector.h"

namespace Selection {

    /**
     * \brief Build the selectors of an evolution file (see File::EvolutionLoader).
     *
     * Default types: RandomSelector (replacement = true), TournamentSelector (sizeTournament = 3, replacement = true), TruncationSelector,
     * each with an optional name, the name of its class by default.
     */
    class SelectorFactory : public File::Factory<Selector> {
      public:
        /// Constructor, with the default types (see registerDefaultTypes).
        SelectorFactory() : Factory("selector")
        {
            this->registerDefaultTypes();
        }

      private:
        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace Selection

#endif // SELECTION_SELECTOR_FACTORY_H
