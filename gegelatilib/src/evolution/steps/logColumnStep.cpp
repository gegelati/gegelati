#include "evolution/steps/logColumnStep.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <numeric>
#include <sstream>

#include "individual.h"

Evolution::LogColumnStep::LogColumnStep(std::string name, std::function<double(const EvolutionData&)> value, int precision, std::set<std::string> required)
    : Module(std::move(name)), value{std::move(value)}, precision{precision}
{
    for(const std::string& data: required) {
        this->require(data);
    }
}

std::string Evolution::LogColumnStep::format(double value, int precision)
{
    if(std::isnan(value)) {
        return "-";
    }
    std::ostringstream text;
    text << std::fixed << std::setprecision(precision) << value;
    return text.str();
}

void Evolution::LogColumnStep::apply(EvolutionData& data)
{
    // The data of a column may not exist yet in the row of the initial state (e.g. the offspring).
    bool available = true;
    for(const std::string& name: this->requiredList) {
        available = available && data.has(name);
    }
    this->lastValue = available ? this->computeValue(data) : std::nan("");
    this->lastGeneration = data.generation;
    this->hasRun = true;
}

double Evolution::LogColumnStep::computeValue(const EvolutionData& data)
{
    return this->value(data);
}

std::string Evolution::LogColumnStep::text(const EvolutionData& data) const
{
    // A column that did not run during the generation (see setPeriod) has no value.
    if(!this->hasRun || this->lastGeneration != data.generation) {
        return "-";
    }
    return format(this->lastValue, this->precision);
}

double Evolution::GenerationColumn::computeValue(const EvolutionData& data)
{
    return static_cast<double>(data.generation);
}

double Evolution::GenerationTimeColumn::computeValue(const EvolutionData& data)
{
    // The generation 0 lasts since the start of the evolution, the others since the previous row.
    const double time = data.stopwatch.elapsed();
    const double duration = (data.generation == EvolutionData::initGeneration) ? time : time - this->previousTime;
    this->previousTime = time;
    return duration;
}

double Evolution::TotalTimeColumn::computeValue(const EvolutionData& data)
{
    return data.stopwatch.elapsed();
}

double Evolution::PopulationSizeColumn::computeValue(const EvolutionData& data)
{
    return static_cast<double>(data.get<std::vector<std::shared_ptr<Individual>>>(this->population)->size());
}

std::vector<double> Evolution::FitnessColumn::getFitnessValues(const EvolutionData& data) const
{
    std::vector<double> values;
    if(data.isUpToDate(this->fitness)) {
        const std::shared_ptr<const std::map<uint64_t, double>> fitnessValues = data.get<std::map<uint64_t, double>>(this->fitness);
        const std::vector<std::shared_ptr<Individual>>& individuals = *data.get<std::vector<std::shared_ptr<Individual>>>(this->population);
        for(const std::shared_ptr<Individual>& individual: individuals) {
            const std::map<uint64_t, double>::const_iterator found = fitnessValues->find(individual->getIndividualID());
            if(found != fitnessValues->end()) {
                values.push_back(found->second);
            }
        }
    }
    return values;
}

double Evolution::MinFitnessColumn::computeValue(const EvolutionData& data)
{
    const std::vector<double> values = this->getFitnessValues(data);
    return values.empty() ? std::nan("") : *std::min_element(values.begin(), values.end());
}

double Evolution::AvgFitnessColumn::computeValue(const EvolutionData& data)
{
    const std::vector<double> values = this->getFitnessValues(data);
    return values.empty() ? std::nan("") : std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(values.size());
}

double Evolution::MaxFitnessColumn::computeValue(const EvolutionData& data)
{
    const std::vector<double> values = this->getFitnessValues(data);
    return values.empty() ? std::nan("") : *std::max_element(values.begin(), values.end());
}

double Evolution::TestScoreColumn::computeValue(const EvolutionData& data)
{
    return data.isUpToDate(this->score) ? *data.get<double>(this->score) : std::nan("");
}

double Evolution::StepTimeColumn::computeValue(const EvolutionData&)
{
    const std::shared_ptr<const Module> step = this->timed.lock();
    return (step != nullptr) ? step->getLastDuration() : std::nan("");
}
