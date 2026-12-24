#include "evolution/steps/concatIndividualsStep.h"

#include <cstdint>
#include <memory>
#include <set>

#include "individual.h"

void Evolution::ConcatIndividualsStep::apply(EvolutionData& data)
{
    // Concatenate the lists, without the individuals already added if they must be unique.
    std::set<uint64_t> addedIDs;
    std::shared_ptr<std::vector<std::shared_ptr<Individual>>> individuals = std::make_shared<std::vector<std::shared_ptr<Individual>>>();
    for(const std::string& key: this->lists) {
        for(const std::shared_ptr<Individual>& individual: *data.get<std::vector<std::shared_ptr<Individual>>>(key)) {
            const bool isNew = addedIDs.insert(individual->getIndividualID()).second;
            if(isNew || !this->unique) {
                individuals->push_back(individual);
            }
        }
    }

    // Store the result.
    data.set(this->result, std::move(individuals));
}
