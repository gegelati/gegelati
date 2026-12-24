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
#include "evolution/steps/createGeneratorStep.h"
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
    std::string loadErrorInto(const std::string& text, std::shared_ptr<Evolution::Module> module)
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
        return loadErrorInto(text, makeRoot());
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
    // The file creates the generator in the initialization, the configuration stores it in the data.
    expected->getInitialization()->insertBefore("InitPopulation", std::make_shared<Evolution::CreateGeneratorStep>("generator", "LGP"));

    ASSERT_NO_THROW(loader.load(TESTS_DAT_PATH "basicEvolution.json", root));
    EXPECT_EQ(root->summary(), expected->summary()) << "Loaded in the root itself, not in a step of the root";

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
            {"MetricMapTemplate": {"name": "metrics", "metrics": [
                "RewardsMetric",
                {"SampledInputMetric": {"probability": 0.5, "maxInputs": 3, "seed": 1}},
                {"SampledInputMetric": {"probability": 0.5, "maxInputs": 3, "seed": 1}},
                {"SampledInputMetric": {"probability": 0.5, "maxInputs": 3}}
            ]}},
            {"DefaultAssigner": {"name": "Rewards", "metric": "RewardsMetric"}},
            {"TournamentSelector": {"sizeTournament": 3}}
        ]
    })"), root->getData());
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

    ASSERT_NO_THROW(loader.load(TESTS_DAT_PATH "originTPGEvolution.json", tpgRoot));
    EXPECT_EQ(tpgRoot->summary(), expected->summary());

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
        writeFile(R"({"module": {"initialization": [{"CreateArchive": {"archive": "a", "representation": "Graph"}}]}})"));
    EXPECT_EQ(archive->getInitialization()->find("CreateArchive")->requiredData(), (std::set<std::string>{"Graph"}));
}

TEST_F(EvolutionLoaderTest, Log)
{
    // The columns of the log of a TPG evolution, validated and tested.
    std::shared_ptr<Evolution::Module> log = loader.loadModule(writeFile(R"({
        "module": {"steps": [{"Log": {"columns": [
            "Generation",
            {"PopulationSize": {"population": "Population"}},
            {"NbVertices": {"roots": "Population"}},
            {"NbMembers": {"roots": "Population", "memberRepresentation": "LGP"}},
            {"MinFitness": {"population": "Population", "fitness": "trainingFitness"}},
            {"AvgFitness": {"population": "Population", "fitness": "trainingFitness"}},
            {"MaxFitness": {"population": "Population", "fitness": "trainingFitness"}},
            {"MinFitness": {"name": "Val_Min", "population": "Population", "fitness": "validationFitness"}},
            {"AvgFitness": {"name": "Val_Avg", "population": "Population", "fitness": "validationFitness"}},
            {"MaxFitness": {"name": "Val_Max", "population": "Population", "fitness": "validationFitness"}},
            {"TestScore": {"score": "testScore"}},
            "GenerationTime",
            "TotalTime"
        ]}}]}
    })"))->find("Log");

    Evolution::OriginTPGEvolutionConfig config;
    config.memberRepresentation = lgpRep;
    config.nbValidationIterations = 2;
    config.addTest = true;
    EXPECT_EQ(log->summary(), config.buildLogModule()->summary());

    // The default log, with the validation and test columns, has the columns of the log of BasicLogConfig.
    std::shared_ptr<Evolution::Module> basicLog = loader.loadModule(writeFile(R"({
        "module": {"steps": [{"BasicLog": {"name": "Basic", "validationFitness": "validationFitness", "testScore": "testScore"}}]}
    })"))->find("Basic");
    Evolution::BasicLogConfig basicConfig;
    basicConfig.name = "Basic";
    basicConfig.validationFitness = "validationFitness";
    basicConfig.testScore = "testScore";
    EXPECT_EQ(basicLog->summary(), basicConfig.buildModule()->summary());

    EXPECT_NE(loadError(R"({"module": {"steps": [{"Log": {"columns": ["Fitness"]}}]}})")
                  .find("module.steps[0].Log.columns[0].Fitness: unknown log column type 'Fitness'"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, LogFileAndExport)
{
    // A log written to a file, with a separator.
    const std::filesystem::path logPath = std::filesystem::temp_directory_path() / "evolutionLoaderTest_LogFile.csv";
    writtenFiles.push_back(logPath);
    loader.loadModule(writeFile(R"({"module": {"steps": [
        {"Log": {"output": ")" + logPath.generic_string() + R"(", "separator": ";", "columns": ["Generation", {"Generation": {"name": "Again"}}]}}
    ]}})"), root);
    root->evolve(2);
    std::ifstream logFile(logPath);
    std::string line;
    std::vector<std::string> lines;
    while(std::getline(logFile, line)) {
        lines.push_back(line);
    }
    EXPECT_EQ(lines, (std::vector<std::string>{"Gen;Again", "0;0", "1;1", "2;2"}));

    // The best individual needs its fitness, the export of all the individuals does not.
    std::shared_ptr<Evolution::Module> exports = loader.loadModule(writeFile(R"({"module": {"name": "Exports", "steps": [
        {"Export": {"individuals": "Population", "path": "best", "bestFitness": "trainingFitness"}},
        {"Export": {"name": "ExportAll", "individuals": "Population", "path": "all", "oneFilePerGeneration": true}}
    ]}})"));
    EXPECT_EQ(exports->find("Export")->requiredData(), (std::set<std::string>{"Population", "trainingFitness"}));
    EXPECT_EQ(exports->find("ExportAll")->requiredData(), (std::set<std::string>{"Population"}));

    EXPECT_NE(loadError(R"({"module": {"steps": [{"BasicLog": {"output": "/no/such/folder/log.csv"}}]}})").find("cannot open /no/such/folder/log.csv"), std::string::npos);

    // The log closes its file.
    root.reset();
}

TEST_F(EvolutionLoaderTest, StepTimes)
{
    // A log with stepTimes shows the duration of each step of the module holding it.
    std::shared_ptr<Evolution::Module> loaded = loader.loadModule(writeFile(R"({
        "module": {"name": "Evolution", "steps": [
            {"Module": {"name": "First"}},
            {"Module": {"name": "Second", "steps": [{"Module": {"name": "Nested"}}]}},
            {"BasicLog": {"stepTimes": true}}
        ]}
    })"));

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
        "module": {"name": "Custom", "steps": [
            {"Module": {"name": "First"}},
            {"Log": {"columns": [
                "Generation",
                {"StepTime": {"step": "First", "name": "T_First"}},
                "StepTimes",
                "TotalTime"
            ]}}
        ]}
    })"));
    const std::shared_ptr<Evolution::LogModule> customLog = custom->find<Evolution::LogModule>("Log");
    std::vector<std::string> names;
    for(const std::shared_ptr<Evolution::Module>& column: customLog->getSteps()) {
        names.push_back(column->name());
    }
    EXPECT_EQ(names, (std::vector<std::string>{"Gen", "T_First", "First", "Log", "T_Total"}));
    EXPECT_EQ(customLog->find<Evolution::StepTimeColumn>("T_First")->getTimed(), custom->findStep("First"));
    EXPECT_EQ(customLog->find<Evolution::StepTimeColumn>("T_First")->getPrecision(), 4);

    EXPECT_NE(loadError(R"({"module": {"name": "M", "steps": [{"Log": {"columns": [{"StepTime": {"step": "Mutation"}}]}}]}})")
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

    loader.load(writeFile(R"({
        "components": ["StrongMutator"],
        "module": {"steps": [{"Count": {"counter": "Counter", "period": 2}}]}
    })"), root);
    EXPECT_NE(root->getData().get<Mutation::Mutator>("StrongMutator"), nullptr) << "Stored as a Mutator";
    EXPECT_EQ(root->find("Count")->getPeriod(), 2U);

    // Generations 2 and 4.
    EXPECT_EQ(*root->evolve(5).get<int>("Counter"), 2);

    // A component type registered in two factories is ambiguous.
    loader.selectors.add("StrongMutator", [](File::JsonParameters&) {
        return std::make_unique<Selection::TruncationSelector>();
    });
    EXPECT_NE(loadError(R"({"components": ["StrongMutator"], "module": {}})")
                  .find("components[0].StrongMutator: the component type 'StrongMutator' is registered in several factories"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, SettingErrors)
{
    const std::string mutate = R"({"Mutate": {"individuals": "Offspring", "mutator": "PointMutator", "generator": "generator")";

    // Misspelled setting.
    EXPECT_NE(loadError(R"({"module": {"steps": [)" + mutate + R"(, "nbThread": 2}}]}})")
                  .find("module.steps[0].Mutate: unknown setting 'nbThread'"), std::string::npos);
    EXPECT_NE(loadError(R"({"module": {}, "component": []})").find("the file: unknown setting 'component'"), std::string::npos);

    // Unknown type.
    EXPECT_NE(loadError(R"({"module": {"steps": ["Mutation"]}})")
                  .find("module.steps[0].Mutation: unknown step type 'Mutation'"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": ["Tournament"], "module": {}})")
                  .find("components[0].Tournament: unknown component type 'Tournament'"), std::string::npos);

    // Missing setting.
    EXPECT_NE(loadError(R"({"module": {"steps": [{"Mutate": {"individuals": "Offspring", "generator": "generator"}}]}})")
                  .find("module.steps[0].Mutate.mutator: missing setting"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": []})").find("module: missing setting"), std::string::npos);

    // Wrong values.
    EXPECT_NE(loadError(R"({"module": {"steps": [)" + mutate + R"(, "nbThreads": -1}}]}})")
                  .find("module.steps[0].Mutate.nbThreads: expected a non-negative integer"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"RandomSelector": {"replacement": "yes"}}], "module": {}})")
                  .find("components[0].RandomSelector.replacement: expected true or false"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"DefaultAssigner": {"metric": {"SampledInputMetric": {"probability": 0.5}}}}], "module": {}})")
                  .find("components[0].DefaultAssigner.metric.SampledInputMetric.maxInputs: missing setting"), std::string::npos);
    EXPECT_NE(loadError(R"({"module": {"steps": [{"Evaluate": {"evaluated": "Population", "metrics": "m", "problem": "p",
                  "metricTemplate": "t", "nbIterations": 1, "mode": "train"}}]}})").find("module.steps[0].Evaluate.mode: expected TRAINING, VALIDATION or TESTING"), std::string::npos);

    EXPECT_NE(loadError(R"({"module": {"steps": [{"ConcatIndividuals": {"lists": ["A", "B"], "result": "C", "unique": "yes"}}]}})")
                  .find("module.steps[0].ConcatIndividuals.unique: expected true or false"), std::string::npos);

    // The error gives the file.
    const std::string path = writeFile(R"({"components": ["Tournament"], "module": {}})");
    try {
        loader.load(path, root);
        FAIL() << "Unknown type";
    } catch(const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find(path), std::string::npos) << e.what();
    }
}

TEST_F(EvolutionLoaderTest, ComponentNamesAreUnique)
{
    EXPECT_NE(loadError(R"({"components": ["TruncationSelector", "TruncationSelector"], "module": {}})")
                  .find("components[1].TruncationSelector: another component is named 'TruncationSelector'"), std::string::npos);
    EXPECT_NE(loadError(R"({"components": [{"TruncationSelector": {"name": "LGP"}}], "module": {}})")
                  .find("components[0].TruncationSelector: another component is named 'LGP'"), std::string::npos)
        << "Name of a data of the module";
}

TEST_F(EvolutionLoaderTest, DataSetAfterTheLoad)
{
    // Loading needs no data: they are only checked by evolve.
    std::shared_ptr<Evolution::Module> module = loader.load(TESTS_DAT_PATH "basicEvolution.json");
    EXPECT_THROW(module->evolve(1), std::runtime_error) << "No problem and no representation";
    module->getData().set<Evaluation::Problem>(problem->getName(), problem);
    module->getData().set<const Representations::Representation>(lgpRep->getName(), lgpRep);
    EXPECT_NO_THROW(module->evolve(1));
}

TEST_F(EvolutionLoaderTest, FileErrors)
{
    EXPECT_THROW(loader.load(TESTS_DAT_PATH "noSuchFile.json", root), std::runtime_error);
    EXPECT_NE(loadError(R"({"module": {})"), "") << "Not valid JSON";
    EXPECT_NE(loadError(R"({"module": {}} {})"), "") << "Text after the document";
    EXPECT_NE(loadError(R"({"module": {"name": "A", "name": "B"}})"), "") << "Key written twice";
    EXPECT_NE(loadError(R"({"module": {"steps": [{"type": "Log", "columns": []}]}})").find("module.steps[0]: expected {\"Type\": {settings}}"), std::string::npos);
    EXPECT_NE(loadError(R"([])").find("the file: expected an object"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, LoadsTheSectionsSeparately)
{
    // The components then the module of the same file, each method ignoring the other section.
    loader.loadComponents(TESTS_DAT_PATH "basicEvolution.json", root->getData());
    EXPECT_TRUE(root->getData().has("trainingMetricTemplate"));
    EXPECT_EQ(root->size(), 0U);
    loader.loadModule(TESTS_DAT_PATH "basicEvolution.json", root);

    std::shared_ptr<Evolution::Module> whole = makeRoot();
    loader.load(TESTS_DAT_PATH "basicEvolution.json", whole);
    EXPECT_EQ(root->summary(), whole->summary());
    EXPECT_EQ(root->getData().dataNames(), whole->getData().dataNames());

    // The module is required, the components are optional.
    const std::string components = writeFile(R"({"components": ["Replicator"]})");
    const std::string module = writeFile(R"({"module": {"name": "Other"}})");
    EXPECT_THROW(loader.loadModule(components, makeRoot()), std::runtime_error);
    EXPECT_NO_THROW(loader.loadComponents(module, root->getData())) << "The components are optional";
    EXPECT_THROW(loader.load(components, makeRoot()), std::runtime_error) << "load needs the module";
    EXPECT_NO_THROW(loader.load(module, makeRoot())) << "and reads the components if any";

    // The components are already in the module.
    EXPECT_THROW(loader.loadComponents(TESTS_DAT_PATH "basicEvolution.json", root->getData()), std::runtime_error);
}

TEST_F(EvolutionLoaderTest, LoadOverridesTheModule)
{
    const std::string first = writeFile(R"({
        "components": ["TruncationSelector"],
        "module": {"name": "First", "period": 2,
                   "initialization": [{"Module": {"name": "Init"}}], "steps": [{"Module": {"name": "A"}}, {"Module": {"name": "B"}}]}
    })");
    loader.load(first, root);
    EXPECT_EQ(root->name(), "First");
    EXPECT_EQ(root->getPeriod(), 2U);
    EXPECT_EQ(root->size(), 2U);
    ASSERT_NE(root->getInitialization(), nullptr);
    root->evolve(1);

    // The steps and the initialization are replaced, the data are kept.
    loader.load(writeFile(R"({
        "components": ["Replicator"],
        "module": {"steps": [{"Module": {"name": "B"}}]}
    })"), root);
    EXPECT_EQ(root->size(), 1U);
    EXPECT_TRUE(root->has("B"));
    EXPECT_EQ(root->getInitialization(), nullptr);
    EXPECT_EQ(root->name(), "First") << "Not given by the file";
    EXPECT_EQ(root->getPeriod(), 2U) << "Not given by the file";
    EXPECT_TRUE(root->getData().has("TruncationSelector"));
    EXPECT_TRUE(root->getData().has("Replicator"));
    EXPECT_EQ(root->getData().get<Evaluation::Problem>(problem->getName()), problem);
    EXPECT_THROW(root->runGenerations(1), std::runtime_error) << "The new steps are not initialized";

    EXPECT_NE(loadErrorInto(R"({"module": {"BasicLog": {}}})", root).find("module: unknown setting 'BasicLog'"), std::string::npos) << "The module has no type";
}

TEST_F(EvolutionLoaderTest, LoadsANewModule)
{
    const std::string path = writeFile(R"({
        "components": ["TruncationSelector"],
        "module": {"name": "New", "steps": [{"Module": {"name": "A"}}]}
    })");

    std::shared_ptr<Evolution::Module> module = loader.loadModule(path);
    EXPECT_EQ(module->name(), "New");
    EXPECT_TRUE(module->has("A"));
    EXPECT_FALSE(module->getData().has("TruncationSelector"));

    std::shared_ptr<Evolution::Module> whole = loader.load(path);
    EXPECT_TRUE(whole->has("A"));
    EXPECT_TRUE(whole->getData().has("TruncationSelector"));

    // The new module is added explicitly, with its components.
    root->addSubModule(whole);
    EXPECT_EQ(root->find("New"), whole);
    EXPECT_TRUE(root->getData().has("TruncationSelector"));
}

