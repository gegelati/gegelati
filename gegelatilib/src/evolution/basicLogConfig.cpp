#include "evolution/basicLogConfig.h"

#include <stdexcept>

#include "evolution/steps/logColumnStep.h"

void Evolution::BasicLogConfig::addStepTimeColumns(LogModule& log, const Module& module)
{
    for(const std::shared_ptr<Module>& step: module.getSteps()) {
        std::shared_ptr<StepTimeColumn> column = std::make_shared<StepTimeColumn>(step);
        if(log.has("T_Gen")) {
            log.insertBefore("T_Gen", column);
        } else {
            log.addSubModule(column);
        }
    }
}

std::shared_ptr<Evolution::LogModule> Evolution::BasicLogConfig::buildModule() const
{
    if(this->output == nullptr) {
        throw std::runtime_error("Evolution::BasicLogConfig::buildModule: the output is null");
    }

    // Step 1: create the log.
    std::shared_ptr<LogModule> log = std::make_shared<LogModule>(*this->output, this->separator, this->name);
    log->setColumnWidth(this->columnWidth);

    // Step 2: the generation.
    log->addSubModule(std::make_shared<GenerationColumn>());

    // Step 3: the size of the population.
    log->addSubModule(std::make_shared<PopulationSizeColumn>(this->population));

    // Step 4: the minimum, the average and the maximum of the training fitness of the population.
    log->addSubModule(std::make_shared<MinFitnessColumn>(this->population, this->trainingFitness));
    log->addSubModule(std::make_shared<AvgFitnessColumn>(this->population, this->trainingFitness));
    log->addSubModule(std::make_shared<MaxFitnessColumn>(this->population, this->trainingFitness));

    // Step 5: the same for the validation fitness, if any.
    if(!this->validationFitness.empty()) {
        log->addSubModule(std::make_shared<MinFitnessColumn>(this->population, this->validationFitness, "Val_Min"));
        log->addSubModule(std::make_shared<AvgFitnessColumn>(this->population, this->validationFitness, "Val_Avg"));
        log->addSubModule(std::make_shared<MaxFitnessColumn>(this->population, this->validationFitness, "Val_Max"));
    }

    // Step 6: the test score of the best individual, if any, when it was tested during the generation.
    if(!this->testScore.empty()) {
        log->addSubModule(std::make_shared<TestScoreColumn>(this->testScore));
    }

    // Step 7: the time of the generation (since the previous row) and the time since the start of the evolution.
    log->addSubModule(std::make_shared<GenerationTimeColumn>());
    log->addSubModule(std::make_shared<TotalTimeColumn>());
    return log;
}
