#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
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
#include "evolution/steps/logColumnStep.h"
#include "evolution/steps/mutateStep.h"
#include "evolution/steps/selectStep.h"
#include "file/evolutionExporter.h"
#include "file/evolutionLoader.h"
#include "file/yamlFile.h"
#include "fitnessAssignment/assigner.h"
#include "fitnessAssignment/defaultAssigner.h"
#include "instructions/lambdaInstruction.h"
#include "instructions/set.h"
#include "learn/stickGameWithOpponent.h"
#include "metrics/metricMap.h"
#include "metrics/rewardsMetric.h"
#include "metrics/sampledInputMetric.h"
#include "mutation/pointMutator.h"
#include "reproduction/crossover.h"
#include "representations/LGP.h"
#include "representations/TPG.h"
#include "selection/selector.h"
#include "selection/tournamentSelector.h"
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
        const std::filesystem::path path = std::filesystem::temp_directory_path() / ("evolutionLoaderTest_" + testName + "_" + std::to_string(writtenFiles.size()) + ".yaml");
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
    // Same settings as test/dat/basicEvolution.yaml.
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

    ASSERT_NO_THROW(loader.load(TESTS_DAT_PATH "basicEvolution.yaml", root));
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
            # Two metrics with the same settings and seed are measured once.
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

    // Same settings as test/dat/originTPGEvolution.yaml.
    Evolution::OriginTPGEvolutionConfig config;
    config.representation = tpgRep;
    config.memberRepresentation = memberRep;
    config.problem = problem;
    config.sizePopulation = 10;
    config.nbOffspring = 10;
    config.nbTrainingIterations = 2;
    config.logOutput = nullptr;
    std::shared_ptr<Evolution::Module> expected = config.buildModule();

    ASSERT_NO_THROW(loader.load(TESTS_DAT_PATH "originTPGEvolution.yaml", tpgRoot));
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
    loader.mutators.add("StrongMutator", [](File::Parameters& parameters) {
        return std::make_unique<Mutation::PointMutator>(0.9, 0.9, 0.9, 0.9, parameters.getString("name", "StrongMutator"));
    });
    loader.steps.add("Count", [](File::Parameters& parameters) {
        const std::string counter = parameters.getString("counter");
        return std::make_unique<Evolution::LambdaStep>(parameters.getString("name", "Count"), [counter](Evolution::EvolutionData& data) {
            data.set(counter, std::make_shared<int>(data.has(counter) ? *data.get<int>(counter) + 1 : 1));
        }, std::set<std::string>{}, std::set<std::string>{counter});
    });
    EXPECT_THROW(loader.steps.add("Other", nullptr), std::runtime_error) << "A null builder is refused";
    EXPECT_THROW(loader.steps.add("Select", [](File::Parameters&) { return nullptr; }),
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
    loader.selectors.add("StrongMutator", [](File::Parameters&) {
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
    EXPECT_NE(loadError(R"({"components": [{"DefaultAssigner": {"metric": {"SampledInputMetric": {"maxInputs": 0.5}}}}], "module": {}})")
                  .find("components[0].DefaultAssigner.metric.SampledInputMetric.maxInputs: expected a non-negative integer"), std::string::npos);
    EXPECT_NE(loadError(R"({"module": {"steps": [{"Evaluate": {"evaluated": "Population", "metrics": "m", "problem": "p",
                  "metricTemplate": "t", "nbIterations": 1, "mode": "train"}}]}})").find("module.steps[0].Evaluate.mode: expected TRAINING, VALIDATION or TESTING"), std::string::npos);

    EXPECT_NE(loadError(R"({"module": {"steps": [{"ConcatIndividuals": {"lists": ["A", "B"], "result": "C", "unique": "yes"}}]}})")
                  .find("module.steps[0].ConcatIndividuals.unique: expected true or false"), std::string::npos);

    // The error gives the line. A text between quotes is not a number.
    EXPECT_NE(loadError("components:\n  - RandomSelector\n  - TournamentSelector:\n      sizeTournament: \"3\"\nmodule: {}")
                  .find("components[1].TournamentSelector.sizeTournament: expected a non-negative integer (line 4)"), std::string::npos);
    EXPECT_NE(loadError("components:\n  - PointMutator: {pAddNode: 0.5x}\nmodule: {}").find("pAddNode: expected a number (line 2)"), std::string::npos);
    EXPECT_NE(loadError("components:\n  - TournamentSelector: {sizeTournament: 99999999999999999999}\nmodule: {}").find("the integer is too large"), std::string::npos);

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
    std::shared_ptr<Evolution::Module> module = loader.load(TESTS_DAT_PATH "basicEvolution.yaml");
    EXPECT_THROW(module->evolve(1), std::runtime_error) << "No problem and no representation";
    module->getData().set<Evaluation::Problem>(problem->getName(), problem);
    module->getData().set<const Representations::Representation>(lgpRep->getName(), lgpRep);
    EXPECT_NO_THROW(module->evolve(1));
}

TEST_F(EvolutionLoaderTest, FileErrors)
{
    EXPECT_THROW(loader.load(TESTS_DAT_PATH "noSuchFile.yaml", root), std::runtime_error);
    EXPECT_NE(loadError(R"({"module": {})"), "") << "Not valid YAML";
    EXPECT_NE(loadError("module: {}\n---\nmodule: {}").find("expected a single document"), std::string::npos);
    EXPECT_NE(loadError("module:\n  name: A\n  name: B").find("the setting 'name' is written twice (line 3)"), std::string::npos);
    EXPECT_NE(loadError("").find("the file: expected an object"), std::string::npos) << "Empty file";
    EXPECT_NE(loadError(R"({"module": {"steps": [{"type": "Log", "columns": []}]}})").find("module.steps[0]: expected \"Type: {settings}\""), std::string::npos);
    EXPECT_NE(loadError(R"([])").find("the file: expected an object"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, LoadsTheSectionsSeparately)
{
    // The components then the module of the same file, each method ignoring the other section.
    loader.loadComponents(TESTS_DAT_PATH "basicEvolution.yaml", root->getData());
    EXPECT_TRUE(root->getData().has("trainingMetricTemplate"));
    EXPECT_EQ(root->size(), 0U);
    loader.loadModule(TESTS_DAT_PATH "basicEvolution.yaml", root);

    std::shared_ptr<Evolution::Module> whole = makeRoot();
    loader.load(TESTS_DAT_PATH "basicEvolution.yaml", whole);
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
    EXPECT_THROW(loader.loadComponents(TESTS_DAT_PATH "basicEvolution.yaml", root->getData()), std::runtime_error);
}

TEST_F(EvolutionLoaderTest, LoadOverridesTheModule)
{
    const std::string first = writeFile(R"({
        "components": ["TruncationSelector"],
        "module": {"name": "First", "period": 2,
                   "initialization": [{"Module": {"name": "Init"}}], "steps": [{"Module": {"name": "A"}}, {"Module": {"name": "B"}}],
                   "finalization": [{"Module": {"name": "End"}}]}
    })");
    loader.load(first, root);
    ASSERT_NE(root->getFinalization(), nullptr);
    EXPECT_TRUE(root->getFinalization()->has("End"));
    EXPECT_EQ(root->name(), "First");
    EXPECT_EQ(root->getPeriod(), 2U);
    EXPECT_EQ(root->size(), 2U);
    ASSERT_NE(root->getInitialization(), nullptr);
    root->evolve(1);

    // The steps, the initialization and the finalization are replaced, the data are kept.
    loader.load(writeFile(R"({
        "components": ["Replicator"],
        "module": {"steps": [{"Module": {"name": "B"}}]}
    })"), root);
    EXPECT_EQ(root->size(), 1U);
    EXPECT_TRUE(root->has("B"));
    EXPECT_EQ(root->getInitialization(), nullptr);
    EXPECT_EQ(root->getFinalization(), nullptr);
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

TEST_F(EvolutionLoaderTest, DefaultBasicEvolution)
{
    // Objects with their default settings give the same evolution as the default C++ configuration.
    Evolution::BasicEvolutionConfig config;
    config.representation = lgpRep;
    config.problem = problem;
    std::shared_ptr<Evolution::Module> expected = config.buildModule();
    const std::string exportPath = writeFile("");
    loader.load(TESTS_DAT_PATH "defaultEvolution.yaml", root, exportPath);
    std::shared_ptr<Evolution::Module> reloaded = loader.load(exportPath, makeRoot());
    EXPECT_EQ(reloaded->summary(), root->summary());

    const auto evolve = [](Evolution::Module& module) {
        module.remove("Log");
        CounterReset::counterReset();
        return *module.evolve(3, 7).get<std::map<uint64_t, double>>("trainingFitness");
    };
    const std::map<uint64_t, double> expectedFitness = evolve(*expected);
    EXPECT_EQ(expectedFitness.size(), 200U);
    EXPECT_EQ(evolve(*root), expectedFitness);
    EXPECT_EQ(evolve(*reloaded), expectedFitness) << "The exported file gives the same evolution";
    EXPECT_EQ(root->getData().dataNames(), expected->getData().dataNames()) << "The default names are the ones of the configuration";
}

TEST_F(EvolutionLoaderTest, DefaultTPGEvolution)
{
    std::shared_ptr<Representations::LGP> memberRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set,
                                                                                         Data::DataType::type<double>({3}), 10, 20);
    std::shared_ptr<Representations::TPG> tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    const std::function<std::shared_ptr<Evolution::Module>()> makeTPGRoot = [this, memberRep, tpgRep]() {
        std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>("Experiment");
        module->getData().set<Evaluation::Problem>(problem->getName(), problem);
        module->getData().set<const Representations::Representation>(memberRep->getName(), memberRep);
        module->getData().set<const Representations::Representation>(tpgRep->getName(), tpgRep);
        return module;
    };
    Evolution::OriginTPGEvolutionConfig config;
    config.representation = tpgRep;
    config.memberRepresentation = memberRep;
    config.problem = problem;
    config.logOutput = nullptr;
    std::shared_ptr<Evolution::Module> expected = config.buildModule();

    const std::string exportPath = writeFile("");
    std::shared_ptr<Evolution::Module> loaded = loader.load(TESTS_DAT_PATH "defaultTPGEvolution.yaml", makeTPGRoot(), exportPath);
    std::shared_ptr<Evolution::Module> reloaded = loader.load(exportPath, makeTPGRoot());
    EXPECT_EQ(reloaded->summary(), loaded->summary());

    CounterReset::counterReset();
    const std::map<uint64_t, double> expectedFitness = *expected->evolve(3, 4).get<std::map<uint64_t, double>>("trainingFitness");
    CounterReset::counterReset();
    EXPECT_EQ((*loaded->evolve(3, 4).get<std::map<uint64_t, double>>("trainingFitness")), expectedFitness);
    CounterReset::counterReset();
    EXPECT_EQ((*reloaded->evolve(3, 4).get<std::map<uint64_t, double>>("trainingFitness")), expectedFitness) << "The exported file gives the same evolution";
    EXPECT_EQ(loaded->getData().dataNames(), expected->getData().dataNames());
    EXPECT_GT(loaded->getData().get<Evaluation::DataSet>("memberArchive")->size(), 0U);
}

TEST_F(EvolutionLoaderTest, ExportOfTheCompleteConfiguration)
{
    const std::string path = writeFile(R"(
components:
  - MetricMapTemplate
  - DefaultAssigner
  - PointMutator: {pMutateNode: 0.3}
module:
  initialization: [CreateGenerator]
  steps:
    - Mutate: {nbThreads: 2}
    - ConcatIndividuals
)");
    const std::string exportPath = writeFile("");
    loader.load(path, root, exportPath);

    // The settings of the file in their order, then the default ones by name. A default object is marked once.
    std::ifstream stream(exportPath);
    std::string line;
    std::getline(stream, line);
    EXPECT_EQ(line.front(), '#');
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    stream.close();
    EXPECT_EQ(text, R"(components:
  - MetricMapTemplate:
      name: trainingMetricTemplate  # default
      metrics:  # default
        - RewardsMetric: {}
  - DefaultAssigner:
      name: DefaultAssigner  # default
      metric:  # default
        RewardsMetric: {}
  - PointMutator:
      name: PointMutator  # default
      pMutateNode: 0.3
      pAddNode: 0.5  # default
      pRemoveNode: 0.5  # default
      pSwapNodes: 0.5  # default
module:
  name: Experiment  # default
  initialization:
    - CreateGenerator:
        name: CreateGenerator  # default
        generator: generator  # default
        period: 1  # default
        representation: LGP  # default
  steps:
    - Mutate:
        name: Mutate  # default
        nbThreads: 2
        generator: generator  # default
        individuals: Offspring  # default
        mutator: PointMutator  # default
        period: 1  # default
    - ConcatIndividuals:
        name: ConcatIndividuals  # default
        lists: [Population, Offspring]  # default
        period: 1  # default
        result: Candidates  # default
        unique: false  # default
  period: 1  # default
)");

    // The export can be loaded, and exporting it again changes nothing but the marks.
    std::shared_ptr<Evolution::Module> reloaded = loader.load(exportPath, makeRoot());
    EXPECT_EQ(reloaded->summary(), root->summary());

    // An evolution written step by step, with nested lists, is exported too.
    const std::string stepsPath = writeFile("");
    std::shared_ptr<Evolution::Module> steps = loader.load(TESTS_DAT_PATH "basicEvolution.yaml", makeRoot(), stepsPath);
    EXPECT_EQ(loader.load(stepsPath, makeRoot())->summary(), steps->summary());

    EXPECT_THROW(loader.load(path, makeRoot(), path), std::runtime_error) << "The loaded file is not replaced";
    EXPECT_THROW(loader.load(path, makeRoot(), "/no/such/folder/export.yaml"), std::runtime_error);
}

TEST_F(EvolutionLoaderTest, ExportKeepsTheTexts)
{
    // Texts that YAML could read as something else are the same after an export.
    const std::vector<std::string> names{"a: b", "# no comment", "", "null", "~", "- item", "[1, 2]", "a, b", "true", "\"quoted\"", "it's", "back\\slash", " spaces ", "two\nlines"};
    std::shared_ptr<File::ConfigNode> content = std::make_shared<File::ConfigNode>(File::ConfigNode::Kind::OBJECT);
    std::shared_ptr<File::ConfigNode> list = std::make_shared<File::ConfigNode>(File::ConfigNode::Kind::LIST);
    for(const std::string& name: names) {
        content->settings.emplace_back("key " + name, std::make_shared<File::ConfigNode>(File::ConfigNode::Kind::TEXT, name));
        list->items.push_back(std::make_shared<File::ConfigNode>(File::ConfigNode::Kind::TEXT, name));
    }
    content->settings.emplace_back("list", list);
    const File::YamlFile file(writeFile(""));
    file.write(*content, "Texts");
    const std::shared_ptr<File::ConfigNode> back = file.read();
    ASSERT_EQ(back->find("list")->items.size(), names.size());
    for(size_t idx = 0; idx < names.size(); idx++) {
        ASSERT_NE(back->find("key " + names.at(idx)), nullptr) << names.at(idx);
        EXPECT_EQ(back->find("key " + names.at(idx))->kind, File::ConfigNode::Kind::TEXT) << names.at(idx);
        EXPECT_EQ(back->find("key " + names.at(idx))->text, names.at(idx));
        EXPECT_EQ(back->find("list")->items.at(idx)->text, names.at(idx));
    }
}

TEST_F(EvolutionLoaderTest, DefaultComponents)
{
    // A component is found if it is the only one of its kind, whatever its name and whether it is set in C++ or in the file.
    root->getData().set<FitnessAssignment::Assigner>("Mine", std::make_shared<FitnessAssignment::DefaultAssigner>(Metrics::RewardsMetric::staticHash(), "Mine"));
    loader.load(writeFile(R"(
components:
  - TournamentSelector: {name: Small, sizeTournament: 2}
module:
  steps: [AssignFitness, ParentSelection, SurvivorSelection: {nbSelected: 5}]
)"), root);
    EXPECT_EQ(root->find("AssignFitness")->requiredData().count("Mine"), 1U);
    const std::shared_ptr<Evolution::SelectStep> parents = root->find<Evolution::SelectStep>("ParentSelection");
    EXPECT_EQ(parents->getSelector(), "Small");
    EXPECT_EQ(parents->getCandidates(), "Population");
    EXPECT_EQ(parents->getSelected(), "Parents");
    const std::shared_ptr<Evolution::SelectStep> survivors = root->find<Evolution::SelectStep>("SurvivorSelection");
    EXPECT_EQ(survivors->getCandidates(), "Candidates");
    EXPECT_EQ(survivors->getSelected(), "Population");
    EXPECT_EQ(survivors->getNbSelected(), 5U);

    // The types of the roles are exported as the class they build.
    const std::string path = writeFile("");
    File::EvolutionExporter(loader).write(*root, path);
    std::ifstream stream(path);
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    stream.close();
    EXPECT_NE(text.find("    - Select:\n        name: SurvivorSelection\n        candidates: Candidates\n"), std::string::npos) << text;

    // Several components of the kind, or none.
    EXPECT_NE(loadError("components: [RandomSelector, TruncationSelector]\nmodule: {steps: [ParentSelection]}")
                  .find("ParentSelection.selector: missing setting, give the name of one of them: RandomSelector, TruncationSelector (line 2)"), std::string::npos);
    EXPECT_NE(loadError("module: {steps: [Mutate]}").find("Mutate.mutator: missing setting, and the data hold no object of this kind"), std::string::npos);

    // The default metric is the one of the problem: none without problem, the common one if there are several problems.
    EXPECT_NE(loadErrorInto("components: [DefaultAssigner]\nmodule: {}", std::make_shared<Evolution::Module>()).find("DefaultAssigner.metric: missing setting"), std::string::npos);
    std::shared_ptr<Evolution::Module> twoProblems = makeRoot();
    twoProblems->getData().set<Evaluation::Problem>("Other", problem);
    EXPECT_EQ(loadErrorInto("components: [DefaultAssigner, MetricMapTemplate]\nmodule: {}", twoProblems), "");
    EXPECT_EQ(twoProblems->getData().get<FitnessAssignment::Assigner>("DefaultAssigner")->getMetricHash(), Metrics::RewardsMetric::staticHash());
    EXPECT_NE(loadErrorInto("module: {steps: [Evaluate]}", twoProblems).find("give the name of one of them: Other, ReinforcementProblem"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, ExportOfAModule)
{
    // A module built, then changed in C++.
    Evolution::BasicEvolutionConfig config;
    config.representation = lgpRep;
    config.problem = problem;
    config.sizePopulation = 10;
    config.nbOffspring = 5;
    config.nbValidationIterations = 2;
    config.validationPeriod = 2;
    config.addTest = true;
    config.parentSelection = std::make_shared<Selection::TournamentSelector>(2, false, "Small");
    std::shared_ptr<Evolution::Module> built = config.buildModule();
    built->getData().set<Mutation::Mutator>("Strong", std::make_shared<Mutation::PointMutator>(0.123456789, 0.1, 1.0 / 3.0, 0.0, "Strong"));
    built->insertAfter("Mutation", std::make_shared<Evolution::MutateStep>("Offspring", "Strong", "generator", 1, "SecondMutation"));
    built->find("SecondMutation")->setPeriod(2);

    const std::string path = writeFile("");
    File::EvolutionExporter(loader).write(*built, path);
    std::ifstream stream(path);
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    stream.close();
    EXPECT_NE(text.find("# - Problems to set in C++ before the load: ReinforcementProblem"), std::string::npos) << text;
    EXPECT_NE(text.find("# - Representations to set in C++ before the load: LGP"), std::string::npos) << text;
    EXPECT_NE(text.find("in the initialization: generator"), std::string::npos) << text;
    EXPECT_NE(text.find("pMutateNode: 0.123456789"), std::string::npos) << text;
    EXPECT_EQ(text.find("WriteHeader"), std::string::npos) << "The initialization of a log is its own";

    // The file gives the same module, once the data set in C++ are there.
    root->getData().set("generator", config.generator);
    ASSERT_NO_THROW(loader.load(path, root)) << text;
    EXPECT_EQ(root->summary(), built->summary());
    EXPECT_EQ(root->getData().dataNames(), built->getData().dataNames());
    const std::string again = writeFile("");
    File::EvolutionExporter(loader).write(*root, again);
    std::ifstream againStream(again);
    EXPECT_EQ(std::string((std::istreambuf_iterator<char>(againStream)), std::istreambuf_iterator<char>()), text) << "No setting is lost";
    againStream.close();

    // Same seed, same evolution.
    root->remove("Log");
    built->remove("Log");
    CounterReset::counterReset();
    const std::map<uint64_t, double> expected = *built->evolve(5, 3).get<std::map<uint64_t, double>>("trainingFitness");
    CounterReset::counterReset();
    EXPECT_EQ((*root->evolve(5, 3).get<std::map<uint64_t, double>>("trainingFitness")), expected);

    // A module which already ran can be exported.
    EXPECT_NO_THROW(File::EvolutionExporter(loader).write(*built, again));
    EXPECT_THROW(File::EvolutionExporter(loader).write(*built, "/no/such/folder/export.yaml"), std::runtime_error);
}

TEST_F(EvolutionLoaderTest, ExportOfATPGModule)
{
    std::shared_ptr<Representations::LGP> memberRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set,
                                                                                         Data::DataType::type<double>({3}), 10, 20);
    std::shared_ptr<Representations::TPG> tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    for(const bool isArchiveFixed: {false, true}) {
        Evolution::OriginTPGEvolutionConfig config;
        config.representation = tpgRep;
        config.memberRepresentation = memberRep;
        config.problem = problem;
        config.sizePopulation = 10;
        config.nbOffspring = 10;
        config.isArchiveFixed = isArchiveFixed;
        config.archiveInputProbability = 0.2;
        std::shared_ptr<Evolution::Module> built = config.buildModule();

        const std::string path = writeFile("");
        File::EvolutionExporter(loader).write(*built, path);
        std::shared_ptr<Evolution::Module> loaded = std::make_shared<Evolution::Module>();
        loaded->getData().set<Evaluation::Problem>(problem->getName(), problem);
        loaded->getData().set<const Representations::Representation>(memberRep->getName(), memberRep);
        loaded->getData().set<const Representations::Representation>(tpgRep->getName(), tpgRep);
        ASSERT_NO_THROW(loader.load(path, loaded));
        EXPECT_EQ(loaded->summary(), built->summary());

        // The metric of the archive is found from its hash: the evolution is the same.
        built->remove("Log");
        loaded->remove("Log");
        CounterReset::counterReset();
        const Evolution::EvolutionData& expected = built->evolve(4, 3);
        CounterReset::counterReset();
        const Evolution::EvolutionData& actual = loaded->evolve(4, 3);
        EXPECT_EQ((*actual.get<std::map<uint64_t, double>>("trainingFitness")), (*expected.get<std::map<uint64_t, double>>("trainingFitness")));
        EXPECT_GT(actual.get<Evaluation::DataSet>("memberArchive")->size(), 0U);
        EXPECT_EQ(actual.get<Evaluation::DataSet>("memberArchive")->size(), expected.get<Evaluation::DataSet>("memberArchive")->size());
    }
}

TEST_F(EvolutionLoaderTest, ExportOfEveryStep)
{
    // The types that the default evolutions do not use, with settings which are not the default ones.
    const std::filesystem::path logPath = std::filesystem::temp_directory_path() / "evolutionLoaderTest_ExportLog.csv";
    writtenFiles.push_back(logPath);
    const std::string path = writeFile(R"(
components:
  - MetricMapTemplate: {name: metrics, metrics: [PredictionMetric, InputMetric, OutputMetric, SampledInputMetric: {probability: 0.3, maxInputs: 7, seed: 4}]}
  - ClassificationF1Assigner
  - DefaultAssigner: {metric: {SampledInputMetric: {probability: 0.3, maxInputs: 7, seed: 4}}}
  - RandomSelector: {replacement: false}
module:
  name: Every
  period: 3
  initialization:
    - CreateGenerator: {generator: g, representation: r}
  steps:
    - ConcatIndividuals: {lists: [A, B], result: C, unique: true}
    - UpdateLineage: {lineage: l, individuals: C, representation: r}
    - Evaluate: {evaluated: A, metrics: m, problem: p, metricTemplate: metrics, nbIterations: 3, mode: TESTING, nbThreads: 2}
    - Export: {individuals: A, path: best, oneFilePerGeneration: true, bestFitness: f}
    - Module:
        name: Nested
        period: 2
        initialization: [Module: {name: Inner}]
        finalization: [Module: {name: Last}]
        steps: [TestBest: {individuals: A, fitness: f, problem: p, nbIterations: 2, render: true, score: s}]
    - Log:
        output: )" + logPath.generic_string() + R"(
        separator: ";"
        columnWidth: 9
        columns:
          - Generation: {name: G, precision: 1}
          - GenerationTime
          - TotalTime
          - PopulationSize: {population: A}
          - MinFitness: {population: A, fitness: f, precision: 5}
          - AvgFitness: {population: A, fitness: f}
          - MaxFitness: {population: A, fitness: f}
          - TestScore: {score: s}
          - StepTime: {step: Nested, name: T}
          - NbVertices: {roots: A}
          - NbMembers: {roots: A, memberRepresentation: r}
  finalization:
    - GenerateCode: {individuals: A, path: code, bestFitness: best}
)");
    const auto readText = [](const std::string& file) {
        std::ifstream stream(file);
        return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    };
    const std::string complete = writeFile("");
    const std::string first = writeFile("");
    const std::string second = writeFile("");
    {
        std::shared_ptr<Evolution::Module> loaded = loader.load(path, std::make_shared<Evolution::Module>(), complete);
        File::EvolutionExporter(loader).write(*loaded, first);
        std::shared_ptr<Evolution::Module> reloaded = loader.load(first);
        EXPECT_EQ(reloaded->summary(), loaded->summary());
        File::EvolutionExporter(loader).write(*reloaded, second);
    }
    const std::string text = readText(first);
    EXPECT_EQ(readText(second), text);
    for(const std::string setting: {"unique: true", "mode: TESTING", "nbThreads: 2", "oneFilePerGeneration: true", "bestFitness: f", "render: true", "separator: ;", "columnWidth: 9",
                                     "precision: 5", "step: Nested", "seed: 4", "replacement: false", "name: Inner", "memberRepresentation: r", "name: Last", "path: code", "bestFitness: best"}) {
        EXPECT_NE(text.find(setting), std::string::npos) << setting << "\n" << text;
    }
}

// A selector of a user, whose type in the files is not the name of its class.
class FirstSelector : public Selection::TruncationSelector
{
  private:
    size_t rank;

  public:
    FirstSelector(size_t rank, std::string name) : TruncationSelector(std::move(name)), rank{rank} {}

    size_t getRank() const { return this->rank; }
};

TEST_F(EvolutionLoaderTest, ExportOfAUserType)
{
    const File::Factory<Selection::Selector>::Builder builder = [](File::Parameters& parameters) {
        return std::make_unique<FirstSelector>(parameters.getSize("rank"), parameters.getString("name", "First"));
    };
    const auto exporter = [](const FirstSelector& selector, File::ExportedSettings& settings) { settings.set("rank", selector.getRank()); };

    std::shared_ptr<Evolution::Module> built = std::make_shared<Evolution::Module>();
    built->getData().set<Selection::Selector>("Mine", std::make_shared<FirstSelector>(4, "Mine"));
    const std::string path = writeFile("");
    const auto exportText = [&]() {
        File::EvolutionExporter(loader).write(*built, path);
        std::ifstream stream(path);
        return std::string((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    };

    // Without exporter, it is not exported as its base class.
    std::string text = exportText();
    EXPECT_NE(text.find("# - Components without exporter in the loader, to set in C++ before the load: Mine (FirstSelector)"), std::string::npos) << text;
    EXPECT_EQ(text.find("TruncationSelector"), std::string::npos) << text;

    // With an exporter, the registered type is written, and gives the same object.
    loader.selectors.add<FirstSelector>("KeepRank", builder, exporter);
    text = exportText();
    EXPECT_NE(text.find("  - KeepRank:\n      name: Mine\n      rank: 4\n"), std::string::npos) << text;
    EXPECT_EQ(text.find("FirstSelector"), std::string::npos) << text;
    const std::shared_ptr<Evolution::Module> loaded = loader.load(path);
    const std::shared_ptr<FirstSelector> selector = std::dynamic_pointer_cast<FirstSelector>(loaded->getData().get<Selection::Selector>("Mine"));
    ASSERT_NE(selector, nullptr);
    EXPECT_EQ(selector->getRank(), 4U);

    // A class has one exported type, and a refused type is not registered.
    EXPECT_THROW(loader.selectors.add<FirstSelector>("Other", builder, exporter), std::runtime_error);
    EXPECT_THROW(loader.selectors.add<FirstSelector>("Other", builder, nullptr), std::runtime_error);
    EXPECT_FALSE(loader.selectors.has("Other"));
    EXPECT_NO_THROW(loader.selectors.add("Other", builder)) << "Without exporter, several types can build a class";
}

TEST_F(EvolutionLoaderTest, EveryDefaultTypeIsExported)
{
    // The metrics and the components with their default settings: an exporter forgotten in a factory is found here.
    for(const std::string& type: loader.metrics.types()) {
        File::Parameters parameters(std::make_shared<File::ConfigNode>(File::ConfigNode::Kind::OBJECT), type, type);
        EXPECT_TRUE(loader.metrics.canExport(*loader.metrics.build(parameters))) << type;
    }
    std::string components;
    for(const std::vector<std::string>& types: {loader.selectors.types(), loader.mutators.types(), loader.reproducers.types()}) {
        for(const std::string& type: types) {
            components += "  - " + type + "\n";
        }
    }
    const std::string path = writeFile("");
    File::EvolutionExporter(loader).write(*loader.load(writeFile("components:\n" + components + "module: {}\n")), path);
    std::ifstream stream(path);
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    EXPECT_EQ(text.find("Without exporter"), std::string::npos) << text;
    EXPECT_EQ(text.find("without exporter"), std::string::npos) << text;
}

TEST_F(EvolutionLoaderTest, CrossoverSettings)
{
    // The settings are the same after an export.
    const std::string path = writeFile("");
    loader.load(writeFile("components:\n  - Crossover: {nbPoints: 2, proportion: 0.7, mating: false}\nmodule: {}\n"), makeRoot(), path);
    std::shared_ptr<Evolution::Module> exported = std::make_shared<Evolution::Module>("Experiment");
    loader.loadComponents(path, exported->getData());
    const std::shared_ptr<Reproduction::Crossover> crossover
        = std::dynamic_pointer_cast<Reproduction::Crossover>(exported->getData().get<Reproduction::Reproducer>("Crossover"));
    ASSERT_NE(crossover, nullptr);
    EXPECT_EQ(crossover->getNbPoints(), 2U);
    EXPECT_EQ(crossover->getProportion(), 0.7);
    EXPECT_FALSE(crossover->isMating());

    EXPECT_NE(loadError("components:\n  - Crossover: {proportion: 1.5}\nmodule: {}").find("the proportion must be between 0 and 1"), std::string::npos);
}

TEST_F(EvolutionLoaderTest, ExportOfWhatOnlyExistsInCpp)
{
    // It is written as far as possible, and listed at the beginning of the file.
    loader.load(TESTS_DAT_PATH "defaultEvolution.yaml", root);
    root->insertBefore("Mutate", std::make_shared<Evolution::LambdaStep>("Count", [](Evolution::EvolutionData&) {}));
    const std::string path = writeFile("");
    File::EvolutionExporter(loader).write(*root, path);
    std::ifstream stream(path);
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    stream.close();
    EXPECT_NE(text.find("# - Without exporter in the loader, to remove from the file or to register: Count (LambdaStep)"), std::string::npos) << text;
    EXPECT_NE(text.find("    - LambdaStep:\n        name: Count\n"), std::string::npos) << text;
    std::shared_ptr<Evolution::Module> other = makeRoot();
    EXPECT_THROW(loader.load(path, other), std::runtime_error) << "The step is not lost silently";
}
