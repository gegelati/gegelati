#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "activationFunctions/argMax.h"
#include "evaluation/reinforcementProblem.h"
#include "evolution/basicEvolutionConfig.h"
#include "evolution/basicLogConfig.h"
#include "evolution/originTPGEvolutionConfig.h"
#include "evaluation/dataset.h"
#include "evolution/steps/lambdaStep.h"
#include "file/evolutionLoader.h"
#include "fitnessAssignment/assigner.h"
#include "instructions/lambdaInstruction.h"
#include "instructions/set.h"
#include "learn/stickGameWithOpponent.h"
#include "metrics/metricMap.h"
#include "metrics/rewardsMetric.h"
#include "metrics/sampledInputMetric.h"
#include "mutation/pointMutator.h"
#include "representations/LGP.h"
#include "representations/TPG.h"
#include "selection/selector.h"
#include "selection/truncationSelector.h"
#include "util/counterReset.h"

class EvolutionLoaderTest : public ::testing::Test
{
  protected:
    Instructions::Set set;
    std::shared_ptr<Evaluation::ReinforcementEnvironment> le;
    std::shared_ptr<Representations::LGP> lgpRep;
    std::shared_ptr<Evaluation::ReinforcementProblem> problem;

    // Loader with the default types.
    File::EvolutionLoader loader;

    // Module in which the files are loaded, with the problem and the representation of the fixture.
    std::shared_ptr<Evolution::Module> root;

    // Files written by the test, removed after it.
    std::vector<std::filesystem::path> writtenFiles;

    virtual void SetUp()
    {
        CounterReset::counterReset();
        auto add = [](double a, double b) -> double { return a + b; };
        auto minus = [](int a, double b) -> double { return a - b; };
        auto times = [](double a, int b) -> double { return a * b; };
        auto div = [](int a, double b) -> double { return a / b; };

        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(add));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, int, double>>(minus));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, int>>(times));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, int, double>>(div));

        le = std::make_shared<StickGameWithOpponent>();
        lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
        lgpRep->addOutputFunction(std::make_unique<ActivationFunctions::ArgMax<double>>(lgpRep->getDimensionFlow().getOutputDimension()));
        problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);
        root = makeRoot();
    }

    // Return a module with the problem and the representation of the fixture in its data.
    std::shared_ptr<Evolution::Module> makeRoot()
    {
        std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>("Experiment");
        module->getData().set<Evaluation::Problem>(problem->getName(), problem);
        module->getData().set<const Representations::Representation>(lgpRep->getName(), lgpRep);
        return module;
    }

    virtual void TearDown()
    {
        for(const std::filesystem::path& path: writtenFiles) {
            std::filesystem::remove(path);
        }
    }

    // Write a file in the temporary folder, removed after the test, and return its path.
    std::string writeFile(const std::string& text)
    {
        const std::string testName = ::testing::UnitTest::GetInstance()->current_test_info()->name();
        const std::filesystem::path path = std::filesystem::temp_directory_path() / ("evolutionLoaderTest_" + testName + "_" + std::to_string(writtenFiles.size()) + ".json");
        std::ofstream(path) << text;
        writtenFiles.push_back(path);
        return path.string();
    }

    // Load a file holding the text into a module, and return the error, empty if it loads.
    std::string loadErrorInto(const std::string& text, Evolution::Module& module)
    {
        try {
            loader.load(writeFile(text), module);
        } catch(const std::runtime_error& e) {
            return e.what();
        }
        return "";
    }

    // Load a file holding the text into a new module, and return the error, empty if it loads.
    std::string loadError(const std::string& text)
    {
        return loadErrorInto(text, *makeRoot());
    }
};

TEST_F(EvolutionLoaderTest, LoadsTheBasicEvolution)
{
    // Same settings as test/dat/basicEvolution.json.
    Evolution::BasicEvolutionConfig config;
    config.representation = lgpRep;
    config.problem = problem;
    config.sizePopulation = 10;
    config.nbOffspring = 10;
    config.nbTrainingIterations = 2;
    config.nbValidationIterations = 2;
    config.validationPeriod = 2;
    config.addTest = true;
    config.nbTestIterations = 3;
    config.logOutput = nullptr;
    std::shared_ptr<Evolution::Module> expected = config.buildModule();

    std::shared_ptr<Evolution::Module> loaded;
    ASSERT_NO_THROW(loaded = loader.load(TESTS_DAT_PATH "basicEvolution.json", *root));
    EXPECT_EQ(loaded->summary(), expected->summary());
    EXPECT_EQ(root->find("Evolution"), loaded) << "Added to the steps of the root";

    // Same seed, same evolution.
    CounterReset::counterReset();
    const Evolution::EvolutionData& expectedData = expected->evolve(4, 7);
    CounterReset::counterReset();
    const Evolution::EvolutionData& loadedData = root->evolve(4, 7);
    EXPECT_EQ((loadedData.get<std::map<uint64_t, double>>("trainingFitness")->size()), 20U) << "Population and offspring";
    EXPECT_EQ((*loadedData.get<std::map<uint64_t, double>>("trainingFitness")), (*expectedData.get<std::map<uint64_t, double>>("trainingFitness")));
    EXPECT_EQ((*loadedData.get<std::map<uint64_t, double>>("validationFitness")), (*expectedData.get<std::map<uint64_t, double>>("validationFitness")));
    EXPECT_EQ(*loadedData.get<double>("testScore"), *expectedData.get<double>("testScore"));
}

TEST_F(EvolutionLoaderTest, ComponentsAndMetrics)
{
    loader.loadComponents(writeFile(R"({
        "components": [
            // Two metrics with the same settings and seed are measured once.
            {"type": "MetricMapTemplate", "name": "metrics", "metrics": [
                {"type": "RewardsMetric"},
                {"type": "SampledInputMetric", "probability": 0.5, "maxInputs": 3, "seed": 1},
                {"type": "SampledInputMetric", "probability": 0.5, "maxInputs": 3, "seed": 1},
                {"type": "SampledInputMetric", "probability": 0.5, "maxInputs": 3}
            ]},
            {"type": "DefaultAssigner", "name": "Rewards", "metric": {"type": "RewardsMetric"}},
            {"type": "TournamentSelector", "sizeTournament": 3}
        ]
    })"), *root);
    EXPECT_EQ(root->size(), 0U) << "No step loaded";

    const Evolution::EvolutionData& data = root->getData();
    const Metrics::MetricMapTemplate& metrics = *data.get<Metrics::MetricMapTemplate>("metrics");
    EXPECT_EQ(metrics.size(), 3U);
    EXPECT_TRUE(metrics.hasMetricHash(Metrics::RewardsMetric::staticHash()));
    EXPECT_TRUE(metrics.hasMetricHash(Metrics::SampledInputMetric(0.5, 3, 1).hash()));
    EXPECT_TRUE(metrics.hasMetricHash(Metrics::SampledInputMetric(0.5, 3).hash()));

    EXPECT_EQ(data.get<FitnessAssignment::Assigner>("Rewards")->getMetricHash(), Metrics::RewardsMetric::staticHash());
    EXPECT_TRUE(data.has("TournamentSelector")) << "Default name of the class";
    EXPECT_EQ(data.get<Evaluation::Problem>(problem->getName()), problem) << "The data set in C++ are kept";
}

TEST_F(EvolutionLoaderTest, LoadsTheTPGEvolution)
{
    // Representations of the TPG evolution, in the data of a module of their own.
    auto memberRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    std::shared_ptr<Evolution::Module> tpgRoot = std::make_shared<Evolution::Module>("Experiment");
    tpgRoot->getData().set<Evaluation::Problem>(problem->getName(), problem);
    tpgRoot->getData().set<const Representations::Representation>(tpgRep->getName(), tpgRep);
    tpgRoot->getData().set<const Representations::Representation>(memberRep->getName(), memberRep);

    // Same settings as test/dat/originTPGEvolution.json.
    Evolution::OriginTPGEvolutionConfig config;
    config.representation = tpgRep;
    config.memberRepresentation = memberRep;
    config.problem = problem;
    config.sizePopulation = 10;
    config.nbOffspring = 10;
    config.nbTrainingIterations = 2;
    config.logOutput = nullptr;
    std::shared_ptr<Evolution::Module> expected = config.buildModule();

    std::shared_ptr<Evolution::Module> loaded;
    ASSERT_NO_THROW(loaded = loader.load(TESTS_DAT_PATH "originTPGEvolution.json", *tpgRoot));
    EXPECT_EQ(loaded->summary(), expected->summary());

    // Same seed, same evolution.
    CounterReset::counterReset();
    const Evolution::EvolutionData& expectedData = expected->evolve(4, 4);
    CounterReset::counterReset();
    const Evolution::EvolutionData& loadedData = tpgRoot->evolve(4, 4);
    EXPECT_EQ((loadedData.get<std::map<uint64_t, double>>("trainingFitness")->size()), 20U) << "Population and offspring";
    EXPECT_EQ((*loadedData.get<std::map<uint64_t, double>>("trainingFitness")), (*expectedData.get<std::map<uint64_t, double>>("trainingFitness")));
    EXPECT_GT(loadedData.get<Evaluation::DataSet>("memberArchive")->size(), 0U);
    EXPECT_EQ(loadedData.get<Evaluation::DataSet>("memberArchive")->size(), expectedData.get<Evaluation::DataSet>("memberArchive")->size());

    // The archive reads the inputs of its representation when it runs: the step requires the representation.
    std::shared_ptr<Evolution::Module> archive = loader.loadModule(
        writeFile(R"({"module": {"type": "Module", "initialization": [{"type": "CreateArchive", "archive": "a", "representation": "Graph"}]}})"), *root);
    EXPECT_EQ(archive->getInitialization()->find("CreateArchive")->requiredData(), (std::set<std::string>{"Graph"}));
}

TEST_F(EvolutionLoaderTest, Log)
{
    // The columns of the log of a TPG evolution, validated and tested.
    std::shared_ptr<Evolution::Module> log = loader.loadModule(writeFile(R"({
        "module": {"type": "Log", "columns": [
            {"type": "Generation"},
            {"type": "PopulationSize", "population": "Population"},
            {"type": "NbVertices", "roots": "Population"},
            {"type": "NbMembers", "roots": "Population", "memberRepresentation": "LGP"},
            {"type": "MinFitness", "population": "Population", "fitness": "trainingFitness"},
            {"type": "AvgFitness", "population": "Population", "fitness": "trainingFitness"},
            {"type": "MaxFitness", "population": "Population", "fitness": "trainingFitness"},
            {"type": "MinFitness", "name": "Val_Min", "population": "Population", "fitness": "validationFitness"},
            {"type": "AvgFitness", "name": "Val_Avg", "population": "Population", "fitness": "validationFitness"},
            {"type": "MaxFitness", "name": "Val_Max", "population": "Population", "fitness": "validationFitness"},
            {"type": "TestScore", "score": "testScore"},
            {"type": "GenerationTime"},
            {"type": "TotalTime"}
        ]}
    })"), *root);

    Evolution::OriginTPGEvolutionConfig config;
    config.memberRepresentation = lgpRep;
    config.nbValidationIterations = 2;
    config.addTest = true;
    EXPECT_EQ(log->summary(), config.buildLogModule()->summary());

    // The default log, with the validation and test columns, has the columns of the log of BasicLogConfig.
    std::shared_ptr<Evolution::Module> basicLog = loader.loadModule(writeFile(R"({
        "module": {"type": "BasicLog", "name": "Basic", "validationFitness": "validationFitness", "testScore": "testScore"}
    })"), *root);
    Evolution::BasicLogConfig basicConfig;
    basicConfig.name = "Basic";
    basicConfig.validationFitness = "validationFitness";
    basicConfig.testScore = "testScore";
    EXPECT_EQ(basicLog->summary(), basicConfig.buildModule()->summary());

    EXPECT_NE(loadError(R"({"module": {"type": "Log", "columns": [{"type": "Fitness"}]}})")
                  .find("module.columns[0].type: unknown log column type 'Fitness'"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, LogFileAndExport)
{
    // A log written to a file, with a separator.
    const std::filesystem::path logPath = std::filesystem::temp_directory_path() / "evolutionLoaderTest_LogFile.csv";
    writtenFiles.push_back(logPath);
    std::shared_ptr<Evolution::Module> module = loader.loadModule(writeFile(R"({"module": {"type": "Module", "steps": [
        {"type": "Log", "output": ")" + logPath.generic_string() + R"(", "separator": ";", "columns": [{"type": "Generation"}, {"type": "Generation", "name": "Again"}]}
    ]}})"), *root);
    root->evolve(2);
    std::ifstream logFile(logPath);
    std::string line;
    std::vector<std::string> lines;
    while(std::getline(logFile, line)) {
        lines.push_back(line);
    }
    EXPECT_EQ(lines, (std::vector<std::string>{"Gen;Again", "0;0", "1;1", "2;2"}));

    // The best individual needs its fitness, the export of all the individuals does not.
    std::shared_ptr<Evolution::Module> exports = loader.loadModule(writeFile(R"({"module": {"type": "Module", "name": "Exports", "steps": [
        {"type": "Export", "individuals": "Population", "path": "best", "bestFitness": "trainingFitness"},
        {"type": "Export", "name": "ExportAll", "individuals": "Population", "path": "all", "oneFilePerGeneration": true}
    ]}})"), *makeRoot());
    EXPECT_EQ(exports->find("Export")->requiredData(), (std::set<std::string>{"Population", "trainingFitness"}));
    EXPECT_EQ(exports->find("ExportAll")->requiredData(), (std::set<std::string>{"Population"}));

    EXPECT_NE(loadError(R"({"module": {"type": "BasicLog", "output": "/no/such/folder/log.csv"}})").find("cannot open /no/such/folder/log.csv"), std::string::npos);

    // The log closes its file.
    module.reset();
    root.reset();
}

TEST_F(EvolutionLoaderTest, StepTimes)
{
    // A log with stepTimes shows the duration of each step of the module holding it.
    std::shared_ptr<Evolution::Module> loaded = loader.loadModule(writeFile(R"({
        "module": {"type": "Module", "name": "Evolution", "steps": [
            {"type": "Module", "name": "First"},
            {"type": "Module", "name": "Second", "steps": [{"type": "Module", "name": "Nested"}]},
            {"type": "BasicLog", "stepTimes": true}
        ]}
    })"), *root);

    // Same module in C++, timed by BasicLogConfig::addStepTimeColumns.
    std::shared_ptr<Evolution::Module> expected = std::make_shared<Evolution::Module>("Evolution");
    expected->addSubModule(std::make_shared<Evolution::Module>("First"));
    std::shared_ptr<Evolution::Module> second = std::make_shared<Evolution::Module>("Second");
    second->addSubModule(std::make_shared<Evolution::Module>("Nested"));
    expected->addSubModule(second);
    std::shared_ptr<Evolution::LogModule> expectedLog = Evolution::BasicLogConfig().buildModule();
    expected->addSubModule(expectedLog);
    Evolution::BasicLogConfig::addStepTimeColumns(*expectedLog, *expected);
    EXPECT_EQ(loaded->summary(), expected->summary());

    const std::shared_ptr<Evolution::LogModule> log = loaded->find<Evolution::LogModule>("Log");
    EXPECT_EQ(log->find<Evolution::StepTimeColumn>("Second")->getTimed(), loaded->findStep("Second"));

    // A log of chosen columns: one step, then all the steps.
    std::shared_ptr<Evolution::Module> custom = loader.loadModule(writeFile(R"({
        "module": {"type": "Module", "name": "Custom", "steps": [
            {"type": "Module", "name": "First"},
            {"type": "Log", "columns": [
                {"type": "Generation"},
                {"type": "StepTime", "step": "First", "name": "T_First"},
                {"type": "StepTimes"},
                {"type": "TotalTime"}
            ]}
        ]}
    })"), *root);
    const std::shared_ptr<Evolution::LogModule> customLog = custom->find<Evolution::LogModule>("Log");
    std::vector<std::string> names;
    for(const std::shared_ptr<Evolution::Module>& column: customLog->getSteps()) {
        names.push_back(column->name());
    }
    EXPECT_EQ(names, (std::vector<std::string>{"Gen", "T_First", "First", "Log", "T_Total"}));
    EXPECT_EQ(customLog->find<Evolution::StepTimeColumn>("T_First")->getTimed(), custom->findStep("First"));
    EXPECT_EQ(customLog->find<Evolution::StepTimeColumn>("T_First")->getPrecision(), 4);

    EXPECT_NE(loadError(R"({"module": {"type": "Module", "name": "M", "steps": [{"type": "Log", "columns": [{"type": "StepTime", "step": "Mutation"}]}]}})")
                  .find("the log 'Log' times the step 'Mutation', which is not in the module 'M'"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, UserTypes)
{
    loader.mutators.add("StrongMutator", [](File::JsonParameters& parameters) {
        return std::make_unique<Mutation::PointMutator>(0.9, 0.9, 0.9, 0.9, parameters.getString("name", "StrongMutator"));
    });
    loader.steps.add("Count", [](File::JsonParameters& parameters) {
        const std::string counter = parameters.getString("counter");
        return std::make_unique<Evolution::LambdaStep>(parameters.getString("name", "Count"), [counter](Evolution::EvolutionData& data) {
            data.set(counter, std::make_shared<int>(data.has(counter) ? *data.get<int>(counter) + 1 : 1));
        }, std::set<std::string>{}, std::set<std::string>{counter});
    });
    EXPECT_THROW(loader.steps.add("Other", nullptr), std::runtime_error) << "A null builder is refused";
    EXPECT_THROW(loader.steps.add("Select", [](File::JsonParameters&) { return nullptr; }),
                 std::runtime_error)
        << "A type is registered once";
    EXPECT_TRUE(loader.mutators.has("StrongMutator"));

    std::shared_ptr<Evolution::Module> module = loader.load(writeFile(R"({
        "components": [{"type": "StrongMutator"}],
        "module": {"type": "Module", "steps": [{"type": "Count", "counter": "Counter", "period": 2}]}
    })"), *root);
    EXPECT_NE(root->getData().get<Mutation::Mutator>("StrongMutator"), nullptr) << "Stored as a Mutator";
    EXPECT_EQ(module->find("Count")->getPeriod(), 2U);

    // Generations 2 and 4.
    EXPECT_EQ(*root->evolve(5).get<int>("Counter"), 2);

    // A component type registered in two factories is ambiguous.
    loader.selectors.add("StrongMutator", [](File::JsonParameters&) {
        return std::make_unique<Selection::TruncationSelector>();
    });
    EXPECT_NE(loadError(R"({"components": [{"type": "StrongMutator"}], "module": {"type": "Module"}})")
                  .find("components[0].type: the component type 'StrongMutator' is registered in several factories"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, SettingErrors)
{
    const std::string mutate = R"({"type": "Mutate", "individuals": "Offspring", "mutator": "PointMutator", "generator": "generator")";

    // Misspelled setting.
    EXPECT_NE(loadError(R"({"module": {"type": "Module", "steps": [)" + mutate + R"(, "nbThread": 2}]}})")
                  .find("module.steps[0]: unknown setting 'nbThread'"), std::string::npos);
    EXPECT_NE(loadError(R"({"module": {"type": "Module"}, "component": []})").find("the file: unknown setting 'component'"), std::string::npos);

    // Unknown type.
    EXPECT_NE(loadError(R"({"module": {"type": "Module", "steps": [{"type": "Mutation"}]}})")
                  .find("module.steps[0].type: unknown step type 'Mutation'"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"type": "Tournament"}], "module": {"type": "Module"}})")
                  .find("components[0].type: unknown component type 'Tournament'"), std::string::npos);

    // Missing setting.
    EXPECT_NE(loadError(R"({"module": {"type": "Module", "steps": [{"type": "Mutate", "individuals": "Offspring", "generator": "generator"}]}})")
                  .find("module.steps[0].mutator: missing setting"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": []})").find("module: missing setting"), std::string::npos);

    // Wrong values.
    EXPECT_NE(loadError(R"({"module": {"type": "Module", "steps": [)" + mutate + R"(, "nbThreads": -1}]}})")
                  .find("module.steps[0].nbThreads: expected a non-negative integer"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"type": "RandomSelector", "replacement": "yes"}], "module": {"type": "Module"}})")
                  .find("components[0].replacement: expected true or false"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"type": "DefaultAssigner", "metric": {"type": "SampledInputMetric", "probability": 0.5}}], "module": {"type": "Module"}})")
                  .find("components[0].metric.maxInputs: missing setting"), std::string::npos);
    EXPECT_NE(loadError(R"({"module": {"type": "Module", "steps": [{"type": "Evaluate", "evaluated": ["Population"], "metrics": "m", "problem": "p",
                  "metricTemplate": "t", "nbIterations": 1, "mode": "train"}]}})").find("module.steps[0].mode: expected TRAINING, VALIDATION or TESTING"), std::string::npos);

    // The error gives the file.
    const std::string path = writeFile(R"({"components": [{"type": "Tournament"}], "module": {"type": "Module"}})");
    try {
        loader.load(path, *root);
        FAIL() << "Unknown type";
    } catch(const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find(path), std::string::npos) << e.what();
    }
}

TEST_F(EvolutionLoaderTest, ComponentNamesAreUnique)
{
    EXPECT_NE(loadError(R"({"components": [{"type": "TruncationSelector"}, {"type": "TruncationSelector"}], "module": {"type": "Module"}})")
                  .find("components[1]: another component is named 'TruncationSelector'"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"type": "TruncationSelector", "name": "LGP"}], "module": {"type": "Module"}})")
                  .find("components[0]: another component is named 'LGP'"), std::string::npos)
        << "Name of a data of the module";

    // The generator needs a representation given before.
    EXPECT_NE(loadError(R"({"components": [{"type": "GenotypeGenerator", "name": "generator", "representation": "TPG"}], "module": {"type": "Module"}})")
                  .find("components[0].representation: no component named 'TPG'"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, FileErrors)
{
    EXPECT_THROW(loader.load(TESTS_DAT_PATH "noSuchFile.json", *root), std::runtime_error);
    EXPECT_NE(loadError(R"({"module": {"type": "Module"})"), "") << "Not valid JSON";
    EXPECT_NE(loadError(R"({"module": {"type": "Module"}} {})"), "") << "Text after the document";
    EXPECT_NE(loadError(R"({"module": {"type": "Module", "type": "Module"}})"), "") << "Key written twice";
    EXPECT_NE(loadError(R"([])").find("the file: expected an object"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, LoadsTheSectionsSeparately)
{
    // The components then the module of the same file, each method ignoring the other section.
    loader.loadComponents(TESTS_DAT_PATH "basicEvolution.json", *root);
    EXPECT_TRUE(root->getData().has("trainingMetricTemplate"));
    EXPECT_EQ(root->size(), 0U);
    std::shared_ptr<Evolution::Module> loaded = loader.loadModule(TESTS_DAT_PATH "basicEvolution.json", *root);

    std::shared_ptr<Evolution::Module> whole = makeRoot();
    EXPECT_EQ(loaded->summary(), loader.load(TESTS_DAT_PATH "basicEvolution.json", *whole)->summary());
    EXPECT_EQ(root->getData().dataNames(), whole->getData().dataNames());

    // Each method needs its section.
    const std::string components = writeFile(R"({"components": [{"type": "Replicator"}]})");
    const std::string module = writeFile(R"({"module": {"type": "Module", "name": "Other"}})");
    EXPECT_THROW(loader.loadModule(components, *makeRoot()), std::runtime_error);
    EXPECT_THROW(loader.loadComponents(module, *makeRoot()), std::runtime_error);
    EXPECT_THROW(loader.load(components, *makeRoot()), std::runtime_error) << "load needs the module";
    EXPECT_NO_THROW(loader.load(module, *makeRoot())) << "and reads the components if any";

    // The components are already in the module, and its steps already have the name of the module of the file.
    EXPECT_THROW(loader.loadComponents(TESTS_DAT_PATH "basicEvolution.json", *root), std::runtime_error);
    EXPECT_THROW(loader.loadModule(TESTS_DAT_PATH "basicEvolution.json", *root), std::runtime_error);

    // A failed load changes nothing: the components of the file are not stored.
    std::shared_ptr<Evolution::Module> other = makeRoot();
    const std::set<std::string> names = other->getData().dataNames();
    EXPECT_NE(loadErrorInto(R"({"components": [{"type": "Replicator"}], "module": {"type": "Mutation"}})", *other), "");
    EXPECT_EQ(other->getData().dataNames(), names);
    EXPECT_EQ(other->size(), 0U);
}

