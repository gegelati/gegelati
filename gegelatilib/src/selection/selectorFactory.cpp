#include "selection/selectorFactory.h"

#include "selection/randomSelector.h"
#include "selection/tournamentSelector.h"
#include "selection/truncationSelector.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults if they have some.
void Selection::SelectorFactory::registerDefaultTypes()
{
    this->add<RandomSelector>("RandomSelector",
        [](File::Parameters& parameters) {
            return std::make_unique<RandomSelector>(parameters.getBool("replacement", true), parameters.getString("name", "RandomSelector"));
        },
        [](const RandomSelector& selector, File::ExportedSettings& settings) {
            settings.set("replacement", selector.allowsReplacement());
        });
    this->add<TournamentSelector>("TournamentSelector",
        [](File::Parameters& parameters) {
            return std::make_unique<TournamentSelector>(parameters.getSize("sizeTournament", 3), parameters.getBool("replacement", true),
                                                        parameters.getString("name", "TournamentSelector"));
        },
        [](const TournamentSelector& selector, File::ExportedSettings& settings) {
            settings.set("sizeTournament", selector.getSizeTournament());
            settings.set("replacement", selector.allowsReplacement());
        });
    this->add<TruncationSelector>("TruncationSelector",
        [](File::Parameters& parameters) {
            return std::make_unique<TruncationSelector>(parameters.getString("name", "TruncationSelector"));
        },
        [](const TruncationSelector&, File::ExportedSettings&) {});
}
