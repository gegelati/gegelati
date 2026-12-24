#include "util/lineage.h"

#include <algorithm>
#include <limits>
#include <set>

void Util::Lineage::update(const std::vector<std::shared_ptr<const Individual>>& livingIndividuals)
{
    std::set<uint64_t> idsToKeep;
    for(const std::shared_ptr<const Individual>& individual: livingIndividuals) {
        this->parents.emplace(individual->getIndividualID(), individual->getParentIDs());
        idsToKeep.insert(individual->getIndividualID());
    }

    // Keep the living individuals and their ancestors, from the youngest to the oldest.
    std::map<uint64_t, std::vector<uint64_t>> keptParents;
    while(!idsToKeep.empty()) {
        const uint64_t youngestID = *idsToKeep.rbegin();
        idsToKeep.erase(youngestID);

        // An ancestor that died before the first update is unknown: it is added here, without parents.
        const std::vector<uint64_t>& parentIDs = this->parents[youngestID];
        idsToKeep.insert(parentIDs.begin(), parentIDs.end());
        keptParents.emplace(youngestID, parentIDs);
    }
    this->parents = std::move(keptParents);
}

std::map<uint64_t, double> Util::Lineage::getDistances(uint64_t individualID) const
{
    std::map<uint64_t, double> distances;
    for(const auto& [id, parentIDs]: this->parents) {
        distances.emplace(id, std::numeric_limits<double>::infinity());
    }
    distances.at(individualID) = 0;

    // Go up to the ancestors of the individual: from the youngest to the oldest, each child gives its distance to its parents.
    for(auto it = this->parents.rbegin(); it != this->parents.rend(); ++it) {
        const auto& [childID, parentIDs] = *it;
        for(const uint64_t parentID: parentIDs) {
            distances.at(parentID) = std::min(distances.at(parentID), distances.at(childID) + 1);
        }
    }

    // Go down to the descendants of these ancestors: from the oldest to the youngest, each parent gives its distance to its children.
    for(const auto& [childID, parentIDs]: this->parents) {
        for(const uint64_t parentID: parentIDs) {
            distances.at(childID) = std::min(distances.at(childID), distances.at(parentID) + 1);
        }
    }
    return distances;
}
