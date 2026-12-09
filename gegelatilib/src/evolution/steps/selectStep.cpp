#include "evolution/steps/selectStep.h"

#include <stdexcept>


Evolution::SelectStep::SelectStep(std::vector<std::string> candidates, std::string fitness, std::string selector, size_t nbSelected, std::string selected, std::string name)
    : Module(std::move(name)), candidates{std::move(candidates)}, fitness{std::move(fitness)}, selector{std::move(selector)}, nbSelected{nbSelected},
      selected{std::move(selected)}
{
    this->require(this->fitness);
    this->require(this->selector);
    for(const std::string& key: this->candidates) {
        this->require(key);
    }
    this->provide(this->selected);
    if(this->candidates.empty()) {
        throw std::runtime_error("Evolution::SelectStep: the candidates cannot be empty");
    }
}

std::string Evolution::SelectStep::details() const
{
    return std::to_string(this->nbSelected) + " selected";
}

void Evolution::SelectStep::apply(EvolutionData& data)
{
    // Get the data: the candidates indexed by ID, their fitness, and the selector.
    std::unordered_map<uint64_t, std::shared_ptr<Individual>> index;
    for(const std::string& candidate: this->candidates) {
        const std::vector<std::shared_ptr<Individual>>& individuals = *data.get<std::vector<std::shared_ptr<Individual>>>(candidate);
        for(const std::shared_ptr<Individual>& individual: individuals) {
            index.emplace(individual->getIndividualID(), individual);
        }
    }
    const std::map<uint64_t, double>& fitnessValues = *data.get<std::map<uint64_t, double>>(this->fitness);
    Selection::Selector& usedSelector = *data.get<Selection::Selector>(this->selector);

    // Select among the candidates: only their fitness is used.
    std::map<uint64_t, double> candidatesFitness;
    for(const auto& [id, value]: fitnessValues) {
        if(index.count(id) > 0) {
            candidatesFitness.insert(std::make_pair(id, value));
        }
    }
    const std::vector<uint64_t> ids = usedSelector.select(candidatesFitness, this->nbSelected, data.rng);
    std::shared_ptr<std::vector<std::shared_ptr<Individual>>> selectedIndividuals = std::make_shared<std::vector<std::shared_ptr<Individual>>>();
    for(uint64_t id: ids) {
        selectedIndividuals->push_back(index.at(id));
    }

    // Store them.
    data.set(this->selected, std::move(selectedIndividuals));
}
