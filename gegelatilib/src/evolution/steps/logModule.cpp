#include "evolution/steps/logModule.h"

#include <iomanip>
#include <stdexcept>

#include "evolution/steps/lambdaStep.h"

Evolution::LogModule::LogModule(std::ostream& output, std::string separator, std::string name)
    : Module(std::move(name)), output{&output}, separator{std::move(separator)}
{
    // The initialization writes the header, then the row of the initial state.
    this->initialization = std::make_shared<LambdaStep>("WriteHeader", [this](EvolutionData& data) { this->writeInitialRows(data); });
}

void Evolution::LogModule::openFile(const std::string& path)
{
    this->file = std::make_unique<std::ofstream>(path);
    if(!*this->file) {
        throw std::runtime_error("Evolution::LogModule: cannot open " + path);
    }
    this->output = this->file.get();
}

void Evolution::LogModule::writeInitialRows(EvolutionData& data)
{
    this->writeHeader();
    this->apply(data);
}

void Evolution::LogModule::writeLine(const std::vector<std::string>& texts)
{
    for(size_t idx = 0; idx < texts.size(); idx++) {
        if(this->separator.empty()) {
            *this->output << std::right << std::setw(static_cast<int>(this->columnWidth)) << texts.at(idx);
        } else {
            *this->output << ((idx > 0) ? this->separator : "") << texts.at(idx);
        }
    }
    *this->output << std::endl;
}

void Evolution::LogModule::writeHeader()
{
    std::vector<std::string> headings;
    for(const std::shared_ptr<Module>& step: this->steps) {
        if(std::dynamic_pointer_cast<LogColumnStep>(step) != nullptr) {
            headings.push_back(step->name());
        }
    }
    this->writeLine(headings);
}

void Evolution::LogModule::writeRow(const EvolutionData& data)
{
    std::vector<std::string> values;
    for(const std::shared_ptr<Module>& step: this->steps) {
        if(const std::shared_ptr<LogColumnStep> column = std::dynamic_pointer_cast<LogColumnStep>(step)) {
            values.push_back(column->text(data));
        }
    }
    this->writeLine(values);
}

void Evolution::LogModule::apply(EvolutionData& data)
{
    // The columns compute their values, then the row is written.
    Module::apply(data);
    this->writeRow(data);
}
