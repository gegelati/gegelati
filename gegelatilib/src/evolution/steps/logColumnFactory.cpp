#include "evolution/steps/logColumnFactory.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "evolution/steps/logColumnStep.h"
#include "evolution/steps/logModule.h"
#include "evolution/steps/tpgSteps.h"

// The names and precisions by default are the ones of the column classes, hence of the logs of BasicLogConfig and OriginTPGEvolutionConfig.
void Evolution::LogColumnFactory::registerDefaultTypes()
{
    // Generation and times.
    this->add("Generation", [](File::JsonParameters& parameters) {
        const std::string name = parameters.getString("name", "Gen");
        return std::make_unique<GenerationColumn>(name, static_cast<int>(parameters.getSize("precision", 0)));
    });
    this->add("GenerationTime", [](File::JsonParameters& parameters) {
        const std::string name = parameters.getString("name", "T_Gen");
        return std::make_unique<GenerationTimeColumn>(name, static_cast<int>(parameters.getSize("precision", 2)));
    });
    this->add("TotalTime", [](File::JsonParameters& parameters) {
        const std::string name = parameters.getString("name", "T_Total");
        return std::make_unique<TotalTimeColumn>(name, static_cast<int>(parameters.getSize("precision", 2)));
    });

    // Population and fitness.
    this->add("PopulationSize", [](File::JsonParameters& parameters) {
        const std::string population = parameters.getString("population");
        const std::string name = parameters.getString("name", "Pop_Size");
        return std::make_unique<PopulationSizeColumn>(population, name, static_cast<int>(parameters.getSize("precision", 0)));
    });
    this->add("MinFitness", [](File::JsonParameters& parameters) {
        const std::string population = parameters.getString("population");
        const std::string fitness = parameters.getString("fitness");
        const std::string name = parameters.getString("name", "Fit_Min");
        return std::make_unique<MinFitnessColumn>(population, fitness, name, static_cast<int>(parameters.getSize("precision", 2)));
    });
    this->add("AvgFitness", [](File::JsonParameters& parameters) {
        const std::string population = parameters.getString("population");
        const std::string fitness = parameters.getString("fitness");
        const std::string name = parameters.getString("name", "Fit_Avg");
        return std::make_unique<AvgFitnessColumn>(population, fitness, name, static_cast<int>(parameters.getSize("precision", 2)));
    });
    this->add("MaxFitness", [](File::JsonParameters& parameters) {
        const std::string population = parameters.getString("population");
        const std::string fitness = parameters.getString("fitness");
        const std::string name = parameters.getString("name", "Fit_Max");
        return std::make_unique<MaxFitnessColumn>(population, fitness, name, static_cast<int>(parameters.getSize("precision", 2)));
    });
    this->add("TestScore", [](File::JsonParameters& parameters) {
        const std::string score = parameters.getString("score");
        const std::string name = parameters.getString("name", "Test");
        return std::make_unique<TestScoreColumn>(score, name, static_cast<int>(parameters.getSize("precision", 2)));
    });

    // Durations of steps: the columns get their steps once the module is built (see addStepTimes).
    this->add("StepTime", [](File::JsonParameters& parameters) {
        const std::string step = parameters.getString("step");
        const std::string name = parameters.getString("name", step);
        return std::make_unique<StepTimeColumn>(name, step, static_cast<int>(parameters.getSize("precision", 4)));
    });
    this->add("StepTimes", [](File::JsonParameters& parameters) {
        return std::make_unique<StepTimeColumn>("StepTimes", "", static_cast<int>(parameters.getSize("precision", 4)));
    });

    // Graphs of a TPG population.
    this->add("NbVertices", [](File::JsonParameters& parameters) {
        const std::string roots = parameters.getString("roots");
        const std::string name = parameters.getString("name", "NbVertex");
        return std::make_unique<NbVerticesColumn>(roots, name, static_cast<int>(parameters.getSize("precision", 0)));
    });
    this->add("NbMembers", [](File::JsonParameters& parameters) {
        const std::string roots = parameters.getString("roots");
        const std::string memberRepresentation = parameters.getString("memberRepresentation");
        const std::string name = parameters.getString("name", "NbMember");
        return std::make_unique<NbMembersColumn>(roots, memberRepresentation, name, static_cast<int>(parameters.getSize("precision", 0)));
    });
}

void Evolution::LogColumnFactory::addStepTimes(Module& module) const
{
    for(const std::shared_ptr<Module>& step: module.getSteps()) {
        // The step time columns of a log time the steps of the module holding the log.
        if(const std::shared_ptr<LogModule> log = std::dynamic_pointer_cast<LogModule>(step)) {
            // The columns are copied: a StepTimes column is replaced.
            for(const std::shared_ptr<Module>& column: std::vector<std::shared_ptr<Module>>(log->getSteps())) {
                const std::shared_ptr<StepTimeColumn> time = std::dynamic_pointer_cast<StepTimeColumn>(column);
                if(time != nullptr && time->getStep().empty()) {
                    // StepTimes: one column per step of the module.
                    for(const std::shared_ptr<Module>& timed: module.getSteps()) {
                        log->insertBefore(time->name(), std::make_shared<StepTimeColumn>(timed, time->getPrecision()));
                    }
                    log->remove(time->name());
                } else if(time != nullptr) {
                    // StepTime: the step of this name in the module.
                    const std::shared_ptr<const Module> timed = module.findStep(time->getStep());
                    if(timed == nullptr) {
                        throw std::runtime_error("the log '" + log->name() + "' times the step '" + time->getStep() + "', which is not in the module '"
                                                 + module.name() + "'");
                    }
                    time->setTimed(timed);
                }
            }
        }
        this->addStepTimes(*step);
    }
    if(module.getInitialization() != nullptr) {
        this->addStepTimes(*module.getInitialization());
    }
}
