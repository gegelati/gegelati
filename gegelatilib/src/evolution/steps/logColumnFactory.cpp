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
    this->add<GenerationColumn>("Generation",
        [](File::Parameters& parameters) {
            const std::string name = parameters.getString("name", "Gen");
            return std::make_unique<GenerationColumn>(name, static_cast<int>(parameters.getSize("precision", 0)));
        },
        [](const GenerationColumn& column, File::ExportedSettings& settings) {
            settings.set("precision", column.getPrecision());
        });
    this->add<GenerationTimeColumn>("GenerationTime",
        [](File::Parameters& parameters) {
            const std::string name = parameters.getString("name", "T_Gen");
            return std::make_unique<GenerationTimeColumn>(name, static_cast<int>(parameters.getSize("precision", 2)));
        },
        [](const GenerationTimeColumn& column, File::ExportedSettings& settings) {
            settings.set("precision", column.getPrecision());
        });
    this->add<TotalTimeColumn>("TotalTime",
        [](File::Parameters& parameters) {
            const std::string name = parameters.getString("name", "T_Total");
            return std::make_unique<TotalTimeColumn>(name, static_cast<int>(parameters.getSize("precision", 2)));
        },
        [](const TotalTimeColumn& column, File::ExportedSettings& settings) {
            settings.set("precision", column.getPrecision());
        });

    // Population and fitness.
    this->add<PopulationSizeColumn>("PopulationSize",
        [](File::Parameters& parameters) {
            const std::string population = parameters.getString("population", "Population");
            const std::string name = parameters.getString("name", "Pop_Size");
            return std::make_unique<PopulationSizeColumn>(population, name, static_cast<int>(parameters.getSize("precision", 0)));
        },
        [](const PopulationSizeColumn& column, File::ExportedSettings& settings) {
            settings.set("population", column.getPopulation());
            settings.set("precision", column.getPrecision());
        });
    this->add<MinFitnessColumn>("MinFitness",
        [](File::Parameters& parameters) {
            const std::string population = parameters.getString("population", "Population");
            const std::string fitness = parameters.getString("fitness", "trainingFitness");
            const std::string name = parameters.getString("name", "Fit_Min");
            return std::make_unique<MinFitnessColumn>(population, fitness, name, static_cast<int>(parameters.getSize("precision", 2)));
        },
        [](const MinFitnessColumn& column, File::ExportedSettings& settings) {
            settings.set("population", column.getPopulation());
            settings.set("fitness", column.getFitness());
            settings.set("precision", column.getPrecision());
        });
    this->add<AvgFitnessColumn>("AvgFitness",
        [](File::Parameters& parameters) {
            const std::string population = parameters.getString("population", "Population");
            const std::string fitness = parameters.getString("fitness", "trainingFitness");
            const std::string name = parameters.getString("name", "Fit_Avg");
            return std::make_unique<AvgFitnessColumn>(population, fitness, name, static_cast<int>(parameters.getSize("precision", 2)));
        },
        [](const AvgFitnessColumn& column, File::ExportedSettings& settings) {
            settings.set("population", column.getPopulation());
            settings.set("fitness", column.getFitness());
            settings.set("precision", column.getPrecision());
        });
    this->add<MaxFitnessColumn>("MaxFitness",
        [](File::Parameters& parameters) {
            const std::string population = parameters.getString("population", "Population");
            const std::string fitness = parameters.getString("fitness", "trainingFitness");
            const std::string name = parameters.getString("name", "Fit_Max");
            return std::make_unique<MaxFitnessColumn>(population, fitness, name, static_cast<int>(parameters.getSize("precision", 2)));
        },
        [](const MaxFitnessColumn& column, File::ExportedSettings& settings) {
            settings.set("population", column.getPopulation());
            settings.set("fitness", column.getFitness());
            settings.set("precision", column.getPrecision());
        });
    this->add<TestScoreColumn>("TestScore",
        [](File::Parameters& parameters) {
            const std::string score = parameters.getString("score", "testScore");
            const std::string name = parameters.getString("name", "Test");
            return std::make_unique<TestScoreColumn>(score, name, static_cast<int>(parameters.getSize("precision", 2)));
        },
        [](const TestScoreColumn& column, File::ExportedSettings& settings) {
            settings.set("score", column.getScore());
            settings.set("precision", column.getPrecision());
        });

    // Durations of steps: the columns get their steps once the module is built (see addStepTimes).
    this->add<StepTimeColumn>("StepTime",
        [](File::Parameters& parameters) {
            const std::string step = parameters.getString("step");
            const std::string name = parameters.getString("name", step);
            return std::make_unique<StepTimeColumn>(name, step, static_cast<int>(parameters.getSize("precision", 4)));
        },
        [](const StepTimeColumn& column, File::ExportedSettings& settings) {
            settings.set("step", column.getStep());
            settings.set("precision", column.getPrecision());
        });
    // StepTimes is replaced by StepTime columns, which are the ones exported.
    this->add("StepTimes", [](File::Parameters& parameters) {
        return std::make_unique<StepTimeColumn>("StepTimes", "", static_cast<int>(parameters.getSize("precision", 4)));
    });

    // Graphs of a TPG population.
    this->add<NbVerticesColumn>("NbVertices",
        [](File::Parameters& parameters) {
            const std::string roots = parameters.getString("roots", "Population");
            const std::string name = parameters.getString("name", "NbVertex");
            return std::make_unique<NbVerticesColumn>(roots, name, static_cast<int>(parameters.getSize("precision", 0)));
        },
        [](const NbVerticesColumn& column, File::ExportedSettings& settings) {
            settings.set("roots", column.getRoots());
            settings.set("precision", column.getPrecision());
        });
    this->add<NbMembersColumn>("NbMembers",
        [](File::Parameters& parameters) {
            const std::string roots = parameters.getString("roots", "Population");
            const std::string memberRepresentation = parameters.getString("memberRepresentation");
            const std::string name = parameters.getString("name", "NbMember");
            return std::make_unique<NbMembersColumn>(roots, memberRepresentation, name, static_cast<int>(parameters.getSize("precision", 0)));
        },
        [](const NbMembersColumn& column, File::ExportedSettings& settings) {
            settings.set("roots", column.getRoots());
            settings.set("memberRepresentation", column.getMemberRepresentation());
            settings.set("precision", column.getPrecision());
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
    if(module.getFinalization() != nullptr) {
        this->addStepTimes(*module.getFinalization());
    }
}
