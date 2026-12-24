#include "evolution/steps/stepFactory.h"

#include <iostream>
#include <optional>
#include <string>

#include "evolution/steps/assignFitnessStep.h"
#include "evolution/steps/createGeneratorStep.h"
#include "evolution/steps/evaluateStep.h"
#include "evolution/steps/exportStep.h"
#include "evolution/steps/initPopulationStep.h"
#include "evolution/steps/logColumnFactory.h"
#include "evolution/steps/logColumnStep.h"
#include "evolution/steps/logModule.h"
#include "evolution/steps/concatIndividualsStep.h"
#include "evolution/steps/mutateStep.h"
#include "evolution/steps/reproduceStep.h"
#include "evolution/steps/selectStep.h"
#include "evolution/steps/testBestStep.h"
#include "evolution/steps/tpgSteps.h"
#include "evolution/steps/updateLineageStep.h"
#include "evolution/steps/updatePotentialNodesStep.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void Evolution::StepFactory::registerDefaultTypes()
{
    // A module holds steps, run in order, and an optional initialization, run once before. It is built empty: the loader builds its steps.
    this->add("Module", [](File::JsonParameters& parameters) {
        return std::make_unique<Module>(parameters.getString("name", "Steps"));
    });

    this->add("CreateGenerator", [](File::JsonParameters& parameters) {
        return std::make_unique<CreateGeneratorStep>(
            parameters.getString("generator"), parameters.getString("representation"), parameters.getString("name", "CreateGenerator"));
    });
    this->add("InitPopulation", [](File::JsonParameters& parameters) {
        return std::make_unique<InitPopulationStep>(
            parameters.getString("individuals"), parameters.getString("representation"), parameters.getSize("size"),
            parameters.getString("mutator"), parameters.getString("generator"), parameters.getString("name", "InitPopulation"));
    });
    this->add("Evaluate", [](File::JsonParameters& parameters) {
        return std::make_unique<EvaluateStep>(
            parameters.getString("evaluated"), parameters.getString("metrics"), parameters.getString("problem"),
            parameters.getString("metricTemplate"), parameters.getSize("nbIterations"), readMode(parameters),
            parameters.getSize("nbThreads", 1), parameters.getString("name", "Evaluate"));
    });
    this->add("AssignFitness", [](File::JsonParameters& parameters) {
        return std::make_unique<AssignFitnessStep>(
            parameters.getString("metrics"), parameters.getString("fitness"), parameters.getString("assigner"),
            parameters.getString("name", "AssignFitness"));
    });
    this->add("Select", [](File::JsonParameters& parameters) {
        return std::make_unique<SelectStep>(
            parameters.getString("candidates"), parameters.getString("fitness"), parameters.getString("selector"),
            parameters.getSize("nbSelected"), parameters.getString("selected"), parameters.getString("name", "Select"));
    });
    this->add("Reproduce", [](File::JsonParameters& parameters) {
        return std::make_unique<ReproduceStep>(
            parameters.getString("parents"), parameters.getString("reproducer"), parameters.getSize("nbOffspring"),
            parameters.getString("offspring"), parameters.getString("name", "Reproduce"));
    });
    this->add("Mutate", [](File::JsonParameters& parameters) {
        return std::make_unique<MutateStep>(
            parameters.getString("individuals"), parameters.getString("mutator"), parameters.getString("generator"),
            parameters.getSize("nbThreads", 1), parameters.getString("name", "Mutate"));
    });
    this->add("ConcatIndividuals", [](File::JsonParameters& parameters) {
        return std::make_unique<ConcatIndividualsStep>(
            parameters.getStrings("lists"), parameters.getString("result"), parameters.getBool("unique", false),
            parameters.getString("name", "ConcatIndividuals"));
    });
    this->add("UpdatePotentialNodes", [](File::JsonParameters& parameters) {
        return std::make_unique<UpdatePotentialNodesStep>(
            parameters.getString("individuals"), parameters.getString("mutator"), parameters.getString("name", "UpdatePotentialNodes"));
    });
    this->add("UpdateLineage", [](File::JsonParameters& parameters) {
        return std::make_unique<UpdateLineageStep>(
            parameters.getString("lineage"), parameters.getString("individuals"), parameters.getString("representation"),
            parameters.getString("name", "UpdateLineage"));
    });
    this->add("TestBest",[](File::JsonParameters& parameters) {
        return std::make_unique<TestBestStep>(
            parameters.getString("individuals"), parameters.getString("fitness"), parameters.getString("problem"),
            parameters.getSize("nbIterations"), parameters.getBool("render"), parameters.getString("score"),
            parameters.getString("name", "TestBest"));
    });

    // Steps of the TPG evolution (see OriginTPGEvolutionConfig).
    this->add("UpdateGenerator", [](File::JsonParameters& parameters) {
        return std::make_unique<UpdateGeneratorStep>(
            parameters.getString("generator"), parameters.getString("representation"), parameters.getString("memberRepresentation"),
            parameters.getString("memberMutator"), parameters.getString("archive", ""), parameters.getString("vertices", ""),
            parameters.getDouble("teamDestinationProbability", 0.005), parameters.getString("memberGenerator", ""),
            parameters.getString("name", "UpdateGenerator"));
    });
    // The archive stores the inputs of a representation of the data, e.g. set in C++ before the load.
    this->add("CreateArchive", [](File::JsonParameters& parameters) {
        return std::make_unique<CreateArchiveStep>(
            parameters.getString("archive"), parameters.getString("representation"), parameters.getString("name", "CreateArchive"));
    });
    // The metric of the inputs is built to get its hash.
    this->add("UpdateArchive", [this](File::JsonParameters& parameters) {
        File::JsonParameters inputMetric = parameters.getObject("inputMetric");
        return std::make_unique<UpdateArchiveStep>(
            parameters.getString("roots"), parameters.getString("metrics"), this->metrics.build(inputMetric)->hash(),
            parameters.getString("archive"), parameters.getString("memberRepresentation"), parameters.getSize("archiveSize"),
            parameters.getBool("isArchiveFixed"), parameters.getString("name", "UpdateArchive"));
    });
    this->add("ProtectAggregated", [](File::JsonParameters& parameters) {
        return std::make_unique<ProtectAggregatedStep>(
            parameters.getString("roots"), parameters.getString("protectedVertices"), parameters.getString("aggregators"),
            parameters.getString("name", "ProtectAggregated"));
    });

    this->add("Export", [](File::JsonParameters& parameters) {
        std::optional<std::string> bestFitness = std::nullopt;
        if(parameters.has("bestFitness")) {
            bestFitness = parameters.getString("bestFitness");
        }
        return std::make_unique<ExportStep>(
            parameters.getString("individuals"), parameters.getString("path"), parameters.getBool("oneFilePerGeneration", false),
            bestFitness, parameters.getString("name", "Export"));
    });

    // Log of the evolution, its columns built by the factory of the columns (see LogColumnFactory).
    this->add("Log", [this](File::JsonParameters& parameters) {
        std::unique_ptr<LogModule> log = this->createLog(parameters);
        if(parameters.has("columns")) {
            for(File::JsonParameters& column: parameters.getObjects("columns")) {
                log->addSubModule(this->logColumns.build(column));
            }
        }
        return log;
    });

    // Default log: the columns of the log of BasicLogConfig. With stepTimes, a StepTimes column before T_Gen
    // (as BasicLogConfig::addStepTimeColumns), which gets the steps once the module is built (see LogColumnFactory::addStepTimes).
    this->add("BasicLog", [this](File::JsonParameters& parameters) {
        std::unique_ptr<LogModule> log = this->createLog(parameters);
        const std::string population = parameters.getString("population", "Population");
        const std::string trainingFitness = parameters.getString("trainingFitness", "trainingFitness");
        const std::string validationFitness = parameters.getString("validationFitness", "");
        const std::string testScore = parameters.getString("testScore", "");
        const bool stepTimes = parameters.getBool("stepTimes", false);

        log->addSubModule(std::make_shared<GenerationColumn>());
        log->addSubModule(std::make_shared<PopulationSizeColumn>(population));
        log->addSubModule(std::make_shared<MinFitnessColumn>(population, trainingFitness));
        log->addSubModule(std::make_shared<AvgFitnessColumn>(population, trainingFitness));
        log->addSubModule(std::make_shared<MaxFitnessColumn>(population, trainingFitness));
        if(!validationFitness.empty()) {
            log->addSubModule(std::make_shared<MinFitnessColumn>(population, validationFitness, "Val_Min"));
            log->addSubModule(std::make_shared<AvgFitnessColumn>(population, validationFitness, "Val_Avg"));
            log->addSubModule(std::make_shared<MaxFitnessColumn>(population, validationFitness, "Val_Max"));
        }
        if(!testScore.empty()) {
            log->addSubModule(std::make_shared<TestScoreColumn>(testScore));
        }
        if(stepTimes) {
            log->addSubModule(std::make_shared<StepTimeColumn>("StepTimes", ""));
        }
        log->addSubModule(std::make_shared<GenerationTimeColumn>());
        log->addSubModule(std::make_shared<TotalTimeColumn>());
        return log;
    });
}

std::unique_ptr<Evolution::LogModule> Evolution::StepFactory::createLog(File::JsonParameters& parameters) const
{
    const std::string separator = parameters.getString("separator", "");
    const std::string name = parameters.getString("name", "Log");
    std::unique_ptr<LogModule> log = nullptr;
    if(parameters.has("output")) {
        log = std::make_unique<LogModule>(parameters.getString("output"), separator, name);
    } else {
        log = std::make_unique<LogModule>(std::cout, separator, name);
    }
    log->setColumnWidth(parameters.getSize("columnWidth", 14));
    return log;
}

std::unique_ptr<Evolution::Module> Evolution::StepFactory::build(File::JsonParameters& parameters) const
{
    // The period is read first: the base checks that every setting was read.
    const bool hasPeriod = parameters.has("period");
    const size_t period = parameters.getSize("period", 1);
    std::unique_ptr<Module> step = Factory::build(parameters);
    if(hasPeriod) {
        step->setPeriod(period);
    }
    return step;
}

Evaluation::Mode Evolution::StepFactory::readMode(File::JsonParameters& parameters)
{
    const std::string mode = parameters.getString("mode", "TRAINING");
    if(mode == "TRAINING") {
        return Evaluation::Mode::TRAINING;
    }
    if(mode == "VALIDATION") {
        return Evaluation::Mode::VALIDATION;
    }
    if(mode == "TESTING") {
        return Evaluation::Mode::TESTING;
    }
    throw parameters.error("mode", "expected TRAINING, VALIDATION or TESTING, not '" + mode + "'");
}
