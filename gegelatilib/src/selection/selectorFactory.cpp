#include "selection/selectorFactory.h"

#include "selection/randomSelector.h"
#include "selection/tournamentSelector.h"
#include "selection/truncationSelector.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void Selection::SelectorFactory::registerDefaultTypes()
{
    this->add("RandomSelector", [](File::JsonParameters& parameters) {
        return std::make_unique<RandomSelector>(parameters.getBool("replacement"), parameters.getString("name", "RandomSelector"));
    });
    this->add("TournamentSelector", [](File::JsonParameters& parameters) {
        return std::make_unique<TournamentSelector>(parameters.getSize("sizeTournament"), parameters.getBool("replacement", true),
                                                    parameters.getString("name", "TournamentSelector"));
    });
    this->add("TruncationSelector", [](File::JsonParameters& parameters) {
        return std::make_unique<TruncationSelector>(parameters.getString("name", "TruncationSelector"));
    });
}
