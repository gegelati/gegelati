#include "evolution/module.h"

#include <algorithm>
#include <sstream>

std::string Evolution::Module::listNames(const std::set<std::string>& names)
{
    std::string result;
    for(const std::string& name: names) {
        result += (result.empty() ? "" : ", ") + name;
    }
    return result;
}

std::string Evolution::Module::label() const
{
    std::string text = this->details();
    if(this->period > 1) {
        text += (text.empty() ? "" : ", ") + std::string("every ") + std::to_string(this->period) + " generations";
    }
    return this->stepName + (text.empty() ? "" : " (" + text + ")");
}

std::string Evolution::Module::dataText() const
{
    std::string text;
    if(!this->requiredData().empty()) {
        text += "requires: " + listNames(this->requiredData());
    }
    if(!this->providedData().empty()) {
        text += std::string(text.empty() ? "" : " | ") + "provides: " + listNames(this->providedData());
    }
    return text;
}

Evolution::Module& Evolution::Module::setInitialization(std::shared_ptr<Module> initialization)
{
    if(initialization == nullptr) {
        initialization = std::make_shared<Module>(this->data, "Initialization");
    }
    this->data->mergeWith(*initialization->data);
    this->initialization = std::move(initialization);
    return *this->initialization;
}

Evolution::Module& Evolution::Module::setFinalization(std::shared_ptr<Module> finalization)
{
    if(finalization == nullptr) {
        finalization = std::make_shared<Module>(this->data, "Finalization");
    }
    this->data->mergeWith(*finalization->data);
    this->finalization = std::move(finalization);
    return *this->finalization;
}

void Evolution::Module::setPeriod(size_t period)
{
    if(period == 0) {
        throw std::runtime_error("Evolution::Module::setPeriod: the period must be positive");
    }
    this->period = period;
}

std::shared_ptr<Evolution::Module> Evolution::Module::findStep(const std::string& name) const
{
    for(const std::shared_ptr<Module>& step: this->steps) {
        if(step->name() == name) {
            return step;
        }
    }
    return nullptr;
}

std::shared_ptr<Evolution::Module> Evolution::Module::findRecursiveSubModule(const std::string& name) const
{
    if(std::shared_ptr<Module> found = this->findStep(name)) {
        return found;
    }
    for(const std::shared_ptr<Module>& step: this->steps) {
        if(std::shared_ptr<Module> found = step->findRecursiveSubModule(name)) {
            return found;
        }
    }
    return nullptr;
}

bool Evolution::Module::has(const std::string& name) const
{
    return this->findStep(name) != nullptr;
}

Evolution::EvolutionData& Evolution::Module::getData()
{
    return *this->data;
}

const Evolution::EvolutionData& Evolution::Module::getData() const
{
    return *this->data;
}

size_t Evolution::Module::indexOf(const std::string& name) const
{
    for(size_t idx = 0; idx < this->steps.size(); idx++) {
        if(this->steps.at(idx)->name() == name) {
            return idx;
        }
    }
    throw std::runtime_error("Evolution::Module: no step named '" + name + "' in the module '" + this->stepName + "'");
}

void Evolution::Module::checkAdded(const std::shared_ptr<Module>& step, const std::string& replaced) const
{
    if(step == nullptr) {
        throw std::runtime_error("Evolution::Module: cannot add a null step to the module '" + this->stepName + "'");
    }
    if(step->name() != replaced && this->has(step->name())) {
        throw std::runtime_error("Evolution::Module: the module '" + this->stepName + "' already has a step named '" + step->name() + "'");
    }
}

Evolution::Module& Evolution::Module::addSubModule(std::shared_ptr<Module> step)
{
    this->checkAdded(step);
    this->data->mergeWith(*step->data);
    this->steps.push_back(std::move(step));
    return *this;
}

Evolution::Module& Evolution::Module::insertBefore(const std::string& position, std::shared_ptr<Module> step)
{
    this->checkAdded(step);
    const size_t index = this->indexOf(position);
    this->data->mergeWith(*step->data);
    this->steps.insert(this->steps.begin() + index, std::move(step));
    return *this;
}

Evolution::Module& Evolution::Module::insertAfter(const std::string& position, std::shared_ptr<Module> step)
{
    this->checkAdded(step);
    const size_t index = this->indexOf(position);
    this->data->mergeWith(*step->data);
    this->steps.insert(this->steps.begin() + index + 1, std::move(step));
    return *this;
}

Evolution::Module& Evolution::Module::replace(const std::string& replaced, std::shared_ptr<Module> step)
{
    this->checkAdded(step, replaced);
    const size_t index = this->indexOf(replaced);
    this->data->mergeWith(*step->data);
    this->steps.at(index) = std::move(step);
    return *this;
}

Evolution::Module& Evolution::Module::remove(const std::string& removed)
{
    this->steps.erase(this->steps.begin() + this->indexOf(removed));
    return *this;
}

Evolution::Module& Evolution::Module::clear()
{
    this->steps.clear();
    this->initialization = nullptr;
    this->finalization = nullptr;
    this->initialized = false;
    return *this;
}

std::set<std::string> Evolution::Module::requiredData() const
{
    if(this->steps.empty()) {
        return this->requiredList;
    }
    std::set<std::string> required;
    std::set<std::string> provided;
    for(const std::shared_ptr<Module>& step: this->steps) {
        const std::set<std::string> stepRequired = step->requiredData();
        for(const std::string& name: stepRequired) {
            if(provided.find(name) == provided.end()) {
                required.insert(name);
            }
        }
        const std::set<std::string> stepProvided = step->providedData();
        provided.insert(stepProvided.begin(), stepProvided.end());
    }
    return required;
}

std::set<std::string> Evolution::Module::providedData() const
{
    if(this->steps.empty()) {
        return this->providedList;
    }
    std::set<std::string> provided;
    for(const std::shared_ptr<Module>& step: this->steps) {
        const std::set<std::string> stepProvided = step->providedData();
        provided.insert(stepProvided.begin(), stepProvided.end());
    }
    return provided;
}

void Evolution::Module::checkData(std::set<std::string>& available) const
{
    if(this->initialization != nullptr) {
        this->initialization->checkData(available);
    }

    if(!this->steps.empty()) {
        for(const std::shared_ptr<Module>& step: this->steps) {
            step->checkData(available);
        }
        return;
    }
    const std::set<std::string> required = this->requiredData();
    for(const std::string& name: required) {
        if(available.find(name) == available.end()) {
            throw std::runtime_error("Evolution::Module: step '" + this->stepName + "' requires " + name + ", which no previous step provides");
        }
    }
    const std::set<std::string> provided = this->providedData();
    available.insert(provided.begin(), provided.end());
}

void Evolution::Module::apply(EvolutionData& data)
{
    for(const std::shared_ptr<Module>& step: this->steps) {
        if(!step->runsAt(data.generation)) {
            continue;
        }
        const double start = data.stopwatch.elapsed();
        step->apply(data);
        step->lastDuration = data.stopwatch.elapsed() - start;
    }
}

void Evolution::Module::runInitialization(EvolutionData& data)
{
    if(this->initialization != nullptr) {
        this->initialization->apply(data);
    }
    this->initialized = true;
    for(const std::shared_ptr<Module>& step: this->steps) {
        step->runInitialization(data);
    }
}

void Evolution::Module::runFinalization(EvolutionData& data)
{
    for(const std::shared_ptr<Module>& step: this->steps) {
        step->runFinalization(data);
    }
    if(this->finalization != nullptr) {
        this->finalization->apply(data);
    }
}

void Evolution::Module::checkFinalization(std::set<std::string>& available) const
{
    for(const std::shared_ptr<Module>& step: this->steps) {
        step->checkFinalization(available);
    }
    if(this->finalization != nullptr) {
        this->finalization->checkData(available);
    }
}

void Evolution::Module::runGenerations(size_t nbGenerations)
{
    if(!this->initialized) {
        throw std::runtime_error("Evolution::Module::runGenerations: the evolution of the module '" + this->stepName + "' is not initialized, call evolve first");
    }
    EvolutionData& data = *this->data;

    // The generations and the finalizations are checked first, to fail before running anything.
    std::set<std::string> available = data.dataNames();
    this->checkData(available);
    this->checkFinalization(available);

    for(size_t idx = 0; idx < nbGenerations; idx++) {
        data.generation = data.nbGenerationsDone + 1;
        this->apply(data);
        data.nbGenerationsDone++;
    }
    this->runFinalization(data);
}

Evolution::EvolutionData& Evolution::Module::evolve(size_t nbGenerations, uint64_t seed)
{
    EvolutionData& data = *this->data;

    // The initializations, the generations and the finalizations are checked first, to fail before changing anything.
    std::set<std::string> available = data.dataNames();
    this->checkData(available);
    this->checkFinalization(available);

    // A new evolution: every initialization runs again, during the generation 0, and replaces the data of the previous evolution.
    data.generation = EvolutionData::initGeneration;
    data.nbGenerationsDone = 0;
    data.rng.setSeed(seed);
    data.stopwatch.reset();
    this->runInitialization(data);

    this->runGenerations(nbGenerations);
    return data;
}

void Evolution::Module::collectRows(std::vector<std::pair<std::string, std::string>>& rows, const std::string& prefix, const EvolutionData* data,
                                    size_t depth) const
{
    if(depth == 0) {
        return;
    }
    const size_t nbItems = this->steps.size() + ((this->initialization != nullptr) ? 1 : 0) + ((this->finalization != nullptr) ? 1 : 0);
    size_t idxItem = 0;

    // The initialization comes first, then the modules in their order of execution, then the finalization.
    if(this->initialization != nullptr) {
        const bool last = (++idxItem == nbItems);
        std::string left = prefix + (last ? "`- " : "|- ") + "initialization";
        if(data != nullptr) {
            left += this->initialized ? " [done]" : " [pending]";
        }
        if(this->initialization->steps.empty()) {
            rows.emplace_back(left + ": " + this->initialization->label(), this->initialization->dataText());
        } else {
            // The steps of the initialization are at the same level as the steps of the module.
            rows.emplace_back(left, "");
            this->initialization->collectRows(rows, prefix + (last ? "   " : "|  "), data, depth);
        }
    }
    for(const std::shared_ptr<Module>& step: this->steps) {
        const bool last = (++idxItem == nbItems);
        // A module of the last level shown is one row, with the data required and provided by its steps.
        const bool expanded = depth > 1;
        rows.emplace_back(prefix + (last ? "`- " : "|- ") + step->label(), (step->steps.empty() || !expanded) ? step->dataText() : "");
        if(expanded) {
            step->collectRows(rows, prefix + (last ? "   " : "|  "), data, depth - 1);
        } else if(!step->steps.empty() || step->initialization != nullptr || step->finalization != nullptr) {
            // The first hidden modules are listed by name on a single line, "..." standing for the others.
            std::vector<std::string> hiddenNames;
            if(step->initialization != nullptr) {
                hiddenNames.push_back("initialization");
            }
            for(const std::shared_ptr<Module>& subStep: step->steps) {
                hiddenNames.push_back(subStep->name());
            }
            if(step->finalization != nullptr) {
                hiddenNames.push_back("finalization");
            }
            std::string hidden;
            for(size_t idx = 0; idx < std::min(hiddenNames.size(), nbHiddenNamesShown); idx++) {
                hidden += (idx > 0 ? ", " : "") + hiddenNames.at(idx);
            }
            if(hiddenNames.size() > nbHiddenNamesShown) {
                hidden += ", ...";
            }
            rows.emplace_back(prefix + (last ? "   " : "|  ") + "`- (" + hidden + ")", "");
        }
    }
    if(this->finalization != nullptr) {
        const std::string left = prefix + "`- finalization";
        if(this->finalization->steps.empty()) {
            rows.emplace_back(left + ": " + this->finalization->label(), this->finalization->dataText());
        } else {
            // The steps of the finalization are at the same level as the steps of the module.
            rows.emplace_back(left, "");
            this->finalization->collectRows(rows, prefix + "   ", data, depth);
        }
    }
}

std::string Evolution::Module::summary(const EvolutionData* data, size_t depth) const
{
    std::vector<std::pair<std::string, std::string>> rows;
    rows.emplace_back(this->label(), "");
    this->collectRows(rows, "", data, depth);

    // Data of the leaves are aligned in a column.
    size_t width = 0;
    for(const std::pair<std::string, std::string>& row: rows) {
        if(!row.second.empty()) {
            width = std::max(width, row.first.size());
        }
    }
    width = std::min<size_t>(width, 70);

    std::ostringstream result;
    for(const std::pair<std::string, std::string>& row: rows) {
        result << row.first;
        if(!row.second.empty()) {
            result << std::string((row.first.size() < width) ? width - row.first.size() : 0, ' ') << "  " << row.second;
        }
        result << std::string(1, 10);
    }
    if(data != nullptr) {
        result << std::string(1, 10) << data->summary();
    }
    return result.str();
}

std::string Evolution::Module::summary(size_t depth) const
{
    return this->summary(nullptr, depth);
}

std::string Evolution::Module::summary(const EvolutionData& data, size_t depth) const
{
    return this->summary(&data, depth);
}
