#include "evolution/steps/stepFactory.h"

#include <iostream>
#include <optional>
#include <string>

#include "evolution/steps/assignFitnessStep.h"
#include "evolution/steps/createGeneratorStep.h"
#include "evolution/steps/evaluateStep.h"
#include "evolution/steps/exportStep.h"
#include "evolution/steps/generateCodeStep.h"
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

// The settings are named as the parameters of the C++ constructors. By default, the names of the data are the ones of BasicEvolutionConfig and
// OriginTPGEvolutionConfig, so that steps without settings follow each other, and a component is the only one of its kind (see getDataName).
// The exporters do not write the name and the period: File::EvolutionExporter writes them for every step.
void Evolution::StepFactory::registerDefaultTypes()
{
    // A module holds steps, run in order, an optional initialization, run once before, and an optional finalization, run after. It is built empty: the loader builds its steps.
    this->add<Module>("Module",
        [](File::Parameters& parameters) {
            return std::make_unique<Module>(parameters.getString("name", "Steps"));
        },
        [](const Module&, File::ExportedSettings&) {});

    this->add<CreateGeneratorStep>("CreateGenerator",
        [](File::Parameters& parameters) {
            return std::make_unique<CreateGeneratorStep>(
                parameters.getString("generator", "generator"), parameters.getDataName<const Representations::Representation>("representation"), parameters.getString("name", "CreateGenerator"));
        },
        [](const CreateGeneratorStep& step, File::ExportedSettings& settings) {
            settings.set("generator", step.getGenerator());
            settings.set("representation", step.getRepresentation());
        });
    this->add<InitPopulationStep>("InitPopulation",
        [](File::Parameters& parameters) {
            return std::make_unique<InitPopulationStep>(
                parameters.getString("individuals", "Population"), parameters.getDataName<const Representations::Representation>("representation"), parameters.getSize("size", 100),
                parameters.getDataName<Mutation::Mutator>("mutator"), parameters.getString("generator", "generator"), parameters.getString("name", "InitPopulation"));
        },
        [](const InitPopulationStep& step, File::ExportedSettings& settings) {
            settings.set("individuals", step.getIndividuals());
            settings.set("representation", step.getRepresentation());
            settings.set("size", step.getSize());
            settings.set("mutator", step.getMutator());
            settings.set("generator", step.getGenerator());
        });
    this->add<EvaluateStep>("Evaluate",
        [](File::Parameters& parameters) {
            return std::make_unique<EvaluateStep>(
                parameters.getString("evaluated", "Candidates"), parameters.getString("metrics", "trainingMetrics"),
                parameters.getDataName<Evaluation::Problem>("problem"), parameters.getDataName<Metrics::MetricMapTemplate>("metricTemplate"),
                parameters.getSize("nbIterations", 1), readMode(parameters), parameters.getSize("nbThreads", 1),
                parameters.getString("name", "Evaluate"));
        },
        [](const EvaluateStep& step, File::ExportedSettings& settings) {
            settings.set("evaluated", step.getEvaluated());
            settings.set("metrics", step.getMetrics());
            settings.set("problem", step.getProblem());
            settings.set("metricTemplate", step.getMetricTemplate());
            settings.set("nbIterations", step.getNbIterations());
            if(step.getMode() == Evaluation::Mode::TRAINING) {
                settings.set("mode", std::string("TRAINING"));
            } else if(step.getMode() == Evaluation::Mode::VALIDATION) {
                settings.set("mode", std::string("VALIDATION"));
            } else {
                settings.set("mode", std::string("TESTING"));
            }
            settings.set("nbThreads", step.getNbThreads());
        });
    // An Evaluate of the population just created. Exported as an Evaluate, like every step built by several types.
    this->add("InitialEvaluation", [](File::Parameters& parameters) {
        return std::make_unique<EvaluateStep>(
            parameters.getString("evaluated", "Population"), parameters.getString("metrics", "trainingMetrics"),
            parameters.getDataName<Evaluation::Problem>("problem"), parameters.getDataName<Metrics::MetricMapTemplate>("metricTemplate"),
            parameters.getSize("nbIterations", 1), readMode(parameters), parameters.getSize("nbThreads", 1),
            parameters.getString("name", "InitialEvaluation"));
    });
    this->add<AssignFitnessStep>("AssignFitness",
        [](File::Parameters& parameters) {
            return std::make_unique<AssignFitnessStep>(
                parameters.getString("metrics", "trainingMetrics"), parameters.getString("fitness", "trainingFitness"), parameters.getDataName<FitnessAssignment::Assigner>("assigner"),
                parameters.getString("name", "AssignFitness"));
        },
        [](const AssignFitnessStep& step, File::ExportedSettings& settings) {
            settings.set("metrics", step.getMetrics());
            settings.set("fitness", step.getFitness());
            settings.set("assigner", step.getAssigner());
        });
    this->add<SelectStep>("Select",
        [](File::Parameters& parameters) {
            return std::make_unique<SelectStep>(
                parameters.getString("candidates"), parameters.getString("fitness", "trainingFitness"), parameters.getDataName<Selection::Selector>("selector"),
                parameters.getSize("nbSelected"), parameters.getString("selected"), parameters.getString("name", "Select"));
        },
        [](const SelectStep& step, File::ExportedSettings& settings) {
            settings.set("candidates", step.getCandidates());
            settings.set("fitness", step.getFitness());
            settings.set("selector", step.getSelector());
            settings.set("nbSelected", step.getNbSelected());
            settings.set("selected", step.getSelected());
        });
    // The two selections of an evolution: a Select with the data and the name of its role. Exported as a Select.
    this->add("ParentSelection", [](File::Parameters& parameters) {
        return std::make_unique<SelectStep>(
            parameters.getString("candidates", "Population"), parameters.getString("fitness", "trainingFitness"),
            parameters.getDataName<Selection::Selector>("selector"), parameters.getSize("nbSelected", 100),
            parameters.getString("selected", "Parents"), parameters.getString("name", "ParentSelection"));
    });
    this->add("SurvivorSelection", [](File::Parameters& parameters) {
        return std::make_unique<SelectStep>(
            parameters.getString("candidates", "Candidates"), parameters.getString("fitness", "trainingFitness"),
            parameters.getDataName<Selection::Selector>("selector"), parameters.getSize("nbSelected", 100),
            parameters.getString("selected", "Population"), parameters.getString("name", "SurvivorSelection"));
    });
    this->add<ReproduceStep>("Reproduce",
        [](File::Parameters& parameters) {
            return std::make_unique<ReproduceStep>(
                parameters.getString("parents", "Parents"), parameters.getDataName<Reproduction::Reproducer>("reproducer"), parameters.getSize("nbOffspring", 100),
                parameters.getString("offspring", "Offspring"), parameters.getString("name", "Reproduce"));
        },
        [](const ReproduceStep& step, File::ExportedSettings& settings) {
            settings.set("parents", step.getParents());
            settings.set("reproducer", step.getReproducer());
            settings.set("nbOffspring", step.getNbOffspring());
            settings.set("offspring", step.getOffspring());
        });
    this->add<MutateStep>("Mutate",
        [](File::Parameters& parameters) {
            return std::make_unique<MutateStep>(
                parameters.getString("individuals", "Offspring"), parameters.getDataName<Mutation::Mutator>("mutator"), parameters.getString("generator", "generator"),
                parameters.getSize("nbThreads", 1), parameters.getString("name", "Mutate"));
        },
        [](const MutateStep& step, File::ExportedSettings& settings) {
            settings.set("individuals", step.getIndividuals());
            settings.set("mutator", step.getMutator());
            settings.set("generator", step.getGenerator());
            settings.set("nbThreads", step.getNbThreads());
        });
    this->add<ConcatIndividualsStep>("ConcatIndividuals",
        [](File::Parameters& parameters) {
            return std::make_unique<ConcatIndividualsStep>(
                parameters.getStrings("lists", {"Population", "Offspring"}), parameters.getString("result", "Candidates"), parameters.getBool("unique", false),
                parameters.getString("name", "ConcatIndividuals"));
        },
        [](const ConcatIndividualsStep& step, File::ExportedSettings& settings) {
            settings.set("lists", step.getLists());
            settings.set("result", step.getResult());
            settings.set("unique", step.isUnique());
        });
    this->add<UpdatePotentialNodesStep>("UpdatePotentialNodes",
        [](File::Parameters& parameters) {
            return std::make_unique<UpdatePotentialNodesStep>(
                parameters.getString("individuals", "Population"), parameters.getDataName<Mutation::Mutator>("mutator"), parameters.getString("name", "UpdatePotentialNodes"));
        },
        [](const UpdatePotentialNodesStep& step, File::ExportedSettings& settings) {
            settings.set("individuals", step.getIndividuals());
            settings.set("mutator", step.getMutator());
        });
    this->add<UpdateLineageStep>("UpdateLineage",
        [](File::Parameters& parameters) {
            return std::make_unique<UpdateLineageStep>(
                parameters.getString("lineage", "Lineage"), parameters.getString("individuals", "Population"), parameters.getDataName<const Representations::Representation>("representation"),
                parameters.getString("name", "UpdateLineage"));
        },
        [](const UpdateLineageStep& step, File::ExportedSettings& settings) {
            settings.set("lineage", step.getLineage());
            settings.set("individuals", step.getIndividuals());
            settings.set("representation", step.getRepresentation());
        });
    this->add<TestBestStep>("TestBest",
        [](File::Parameters& parameters) {
            return std::make_unique<TestBestStep>(
                parameters.getString("individuals", "Population"), parameters.getString("fitness", "trainingFitness"), parameters.getDataName<Evaluation::Problem>("problem"),
                parameters.getSize("nbIterations", 1), parameters.getBool("render", false), parameters.getString("score", "testScore"),
                parameters.getString("name", "TestBest"));
        },
        [](const TestBestStep& step, File::ExportedSettings& settings) {
            settings.set("individuals", step.getIndividuals());
            settings.set("fitness", step.getFitness());
            settings.set("problem", step.getProblem());
            settings.set("nbIterations", step.getNbIterations());
            settings.set("render", step.isRendered());
            settings.set("score", step.getScore());
        });

    // Steps of the TPG evolution (see OriginTPGEvolutionConfig).
    this->add<UpdateGeneratorStep>("UpdateGenerator",
        [](File::Parameters& parameters) {
            return std::make_unique<UpdateGeneratorStep>(
                parameters.getString("generator", "generator"), parameters.getDataName<const Representations::Representation>("representation"), parameters.getString("memberRepresentation"),
                parameters.getString("memberMutator"), parameters.getString("archive", ""), parameters.getString("vertices", ""),
                parameters.getDouble("teamDestinationProbability", 0.005), parameters.getString("memberGenerator", ""),
                parameters.getString("name", "UpdateGenerator"));
        },
        [](const UpdateGeneratorStep& step, File::ExportedSettings& settings) {
            settings.set("generator", step.getGenerator());
            settings.set("representation", step.getRepresentation());
            settings.set("memberRepresentation", step.getMemberRepresentation());
            settings.set("memberMutator", step.getMemberMutator());
            settings.set("archive", step.getArchive());
            settings.set("vertices", step.getVertices());
            settings.set("teamDestinationProbability", step.getTeamDestinationProbability());
            settings.set("memberGenerator", step.getMemberGenerator());
        });
    // The archive stores the inputs of a representation of the data, e.g. set in C++ before the load.
    this->add<CreateArchiveStep>("CreateArchive",
        [](File::Parameters& parameters) {
            return std::make_unique<CreateArchiveStep>(
                parameters.getString("archive", "memberArchive"), parameters.getDataName<const Representations::Representation>("representation"), parameters.getString("name", "CreateArchive"));
        },
        [](const CreateArchiveStep& step, File::ExportedSettings& settings) {
            settings.set("archive", step.getArchive());
            settings.set("representation", step.getRepresentation());
        });
    // The metric of the inputs is built to get its hash.
    this->add<UpdateArchiveStep>("UpdateArchive",
        [this](File::Parameters& parameters) {
            parameters.addDefaultObject("inputMetric", "SampledInputMetric");
            File::Parameters inputMetric = parameters.getObject("inputMetric");
            return std::make_unique<UpdateArchiveStep>(
                parameters.getString("roots", "Population"), parameters.getString("metrics", "trainingMetrics"), this->metrics.build(inputMetric)->hash(),
                parameters.getString("archive", "memberArchive"), parameters.getString("memberRepresentation"), parameters.getSize("archiveSize", 50),
                parameters.getBool("isArchiveFixed", false), parameters.getString("name", "UpdateArchive"));
        },
        [](const UpdateArchiveStep& step, File::ExportedSettings& settings) {
            settings.set("roots", step.getRoots());
            settings.set("metrics", step.getMetrics());
            settings.setMetric("inputMetric", step.getInputMetric());
            settings.set("archive", step.getArchive());
            settings.set("memberRepresentation", step.getMemberRepresentation());
            settings.set("archiveSize", step.getArchiveSize());
            settings.set("isArchiveFixed", step.hasFixedArchive());
        });
    this->add<ProtectAggregatedStep>("ProtectAggregated",
        [](File::Parameters& parameters) {
            return std::make_unique<ProtectAggregatedStep>(
                parameters.getString("roots", "Population"), parameters.getString("protectedVertices", "protectedVertices"), parameters.getString("aggregators", "aggregators"),
                parameters.getString("name", "ProtectAggregated"));
        },
        [](const ProtectAggregatedStep& step, File::ExportedSettings& settings) {
            settings.set("roots", step.getRoots());
            settings.set("protectedVertices", step.getProtectedVertices());
            settings.set("aggregators", step.getAggregators());
        });

    this->add<ExportStep>("Export",
        [](File::Parameters& parameters) {
            std::optional<std::string> bestFitness = std::nullopt;
            if(parameters.has("bestFitness")) {
                bestFitness = parameters.getString("bestFitness");
            }
            return std::make_unique<ExportStep>(
                parameters.getString("individuals", "Population"), parameters.getString("path"), parameters.getBool("oneFilePerGeneration", false),
                bestFitness, parameters.getString("name", "Export"));
        },
        [](const ExportStep& step, File::ExportedSettings& settings) {
            settings.set("individuals", step.getIndividuals());
            settings.set("path", step.getFilePath());
            settings.set("oneFilePerGeneration", step.hasOneFilePerGeneration());
            if(step.getBestFitness().has_value()) {
                settings.set("bestFitness", *step.getBestFitness());
            }
        });

    this->add<GenerateCodeStep>("GenerateCode",
        [](File::Parameters& parameters) {
            std::optional<std::string> bestFitness = std::nullopt;
            if(parameters.has("bestFitness")) {
                bestFitness = parameters.getString("bestFitness");
            }
            return std::make_unique<GenerateCodeStep>(
                parameters.getString("individuals", "Population"), parameters.getString("path"), bestFitness, parameters.getString("name", "GenerateCode"));
        },
        [](const GenerateCodeStep& step, File::ExportedSettings& settings) {
            settings.set("individuals", step.getIndividuals());
            settings.set("path", step.getFolderPath());
            if(step.getBestFitness().has_value()) {
                settings.set("bestFitness", *step.getBestFitness());
            }
        });

    // Log of the evolution, its columns built by the factory of the columns (see LogColumnFactory).
    this->add<LogModule>("Log",
        [this](File::Parameters& parameters) {
            std::unique_ptr<LogModule> log = this->createLog(parameters);
            if(parameters.has("columns")) {
                for(File::Parameters& column: parameters.getObjects("columns")) {
                    log->addSubModule(this->logColumns.build(column));
                }
            }
            return log;
        },
        [](const LogModule& step, File::ExportedSettings& settings) {
            // Without a file, the log is written to the console.
            if(!step.getFilePath().empty()) {
                settings.set("output", step.getFilePath());
            }
            settings.set("separator", step.getSeparator());
            settings.set("columnWidth", step.getColumnWidth());
        });

    // Default log: the columns of the log of BasicLogConfig. With stepTimes, a StepTimes column before T_Gen
    // (as BasicLogConfig::addStepTimeColumns), which gets the steps once the module is built (see LogColumnFactory::addStepTimes).
    // It has no exporter: it builds a LogModule, exported as a Log with its columns.
    this->add("BasicLog", [this](File::Parameters& parameters) {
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

std::unique_ptr<Evolution::LogModule> Evolution::StepFactory::createLog(File::Parameters& parameters) const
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

std::unique_ptr<Evolution::Module> Evolution::StepFactory::build(File::Parameters& parameters) const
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

Evaluation::Mode Evolution::StepFactory::readMode(File::Parameters& parameters)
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
