#include <gtest/gtest.h>

#include "evaluation/predictionProblem.h"
#include "evaluation/reinforcementProblem.h"
#include "metrics/rewardsMetric.h"
#include "metrics/inputMetric.h"
#include "metrics/outputMetric.h"

#include "learn/stickGameWithOpponent.h"
#include "learn/fakeRepresentation.h"
#include "learn/dataSetExamples.h"

/// Environment that cannot be copied.
class GameWithoutCopy : public StickGameWithOpponent {
    public:
    bool isCopyable() const override { return false; };
};

/// Environment of three actions, each rewarded by its value, which records its resets and counts its renders.
class ThreeActionsEnvironment : public Evaluation::DiscreteReinforcementEnvironment {
    protected:
    size_t nbActionsDone = 0;
    double lastReward = 0.0;

    void applyAction(const Data::DataValue& action) override
    {
        this->nbActionsDone++;
        this->lastReward = static_cast<double>(action.getScalar<size_t>());
    }

    public:
    /// Seeds given to reset.
    std::set<uint64_t> resetSeeds;

    /// Number of calls to render.
    size_t nbRenders = 0;

    ThreeActionsEnvironment() : Evaluation::DiscreteReinforcementEnvironment({Dimensions::Requirement(Data::DataType::type<double>())}, 3)
    {
        this->dataSources.push_back(Data::DataValue::scalar<double>(0.0));
    }

    void reset(size_t seed = 0) override
    {
        this->resetSeeds.insert(seed);
        this->nbActionsDone = 0;
        this->lastReward = 0.0;
    }

    bool isTerminal() const override { return this->nbActionsDone == 3; }

    double getLastReward() const override { return this->lastReward; }

    void render() override { this->nbRenders++; }
};

/// Individual always doing the same action in the environment of a problem.
static Individual createConstantIndividual(const Evaluation::Problem& problem, Data::DataValue action)
{
    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = std::move(action);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    return Individual(rep, std::move(genotype));
}



TEST(ReinforcementProblemTest, Constructor)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem* problem = nullptr;

    ASSERT_NO_THROW(problem = new Evaluation::ReinforcementProblem(environment)) << "Construction failed";

    ASSERT_NO_THROW(delete problem) << "Destruction failed";
}

TEST(ReinforcementProblemTest, getEnvironment)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);

    ASSERT_EQ(&problem.getEnvironment(), environment.get()) << "Returned environment should be the environment used to construct the problem";
}


TEST(ReinforcementProblemTest, computeEvaluationHashes)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);

    std::set<uint64_t> trainingHashes;
    std::set<uint64_t> validationHashes;
    std::set<uint64_t> testingHashes;

    ASSERT_NO_THROW(trainingHashes = problem.computeEvaluationHashes(5, 0, Evaluation::Mode::TRAINING, 0)) << "Computing training hashes failed";
    ASSERT_NO_THROW(validationHashes = problem.computeEvaluationHashes(5, 0, Evaluation::Mode::VALIDATION, 0)) << "Computing validation hashes failed";
    ASSERT_NO_THROW(testingHashes = problem.computeEvaluationHashes(5, 0, Evaluation::Mode::TESTING, 0)) << "Computing testing hashes failed";

    ASSERT_EQ(trainingHashes.size(), 5) << "Training should contain one hash per iteration";
    ASSERT_EQ(validationHashes.size(), 5) << "Validation should contain one hash per iteration";
    ASSERT_EQ(testingHashes.size(), 5) << "Testing should contain one hash per iteration";

    ASSERT_EQ(trainingHashes, problem.computeEvaluationHashes(5, 0, Evaluation::Mode::TRAINING, 0)) << "Training hashes should be deterministic";
    ASSERT_EQ(validationHashes, problem.computeEvaluationHashes(5, 42, Evaluation::Mode::VALIDATION, 0)) << "Validation hashes should not depend on generation number";
    ASSERT_EQ(testingHashes, problem.computeEvaluationHashes(5, 42, Evaluation::Mode::TESTING, 0)) << "Testing hashes should not depend on generation number";
    ASSERT_NE(trainingHashes, problem.computeEvaluationHashes(5, 1, Evaluation::Mode::TRAINING, 0)) << "Training hashes should depend on generation number";
    ASSERT_NE(validationHashes, problem.computeEvaluationHashes(5, 0, Evaluation::Mode::VALIDATION, 1)) << "Validation hashes should depend on problem seed";
    ASSERT_NE(validationHashes, problem.computeEvaluationHashes(5, 0, Evaluation::Mode::TESTING, 0)) << "Validation and testing hashes should use different modes";
}

TEST(ReinforcementProblemTest, dimensions)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);

    ASSERT_NO_THROW(problem.getInputDimensions()) << "Getting input dimensions failed";
    ASSERT_NO_THROW(problem.getOutputDimension()) << "Getting output dimension failed";

    ASSERT_EQ(problem.getInputDimensions(), environment->getInputDimensions()) << "Input dimensions should match the environment";
    ASSERT_EQ(problem.getOutputDimension(), environment->getOutputDimension()) << "Output dimension should match the environment";
}
TEST(ReinforcementProblemTest, extractNoMetric)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<size_t>(1);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));
    ASSERT_TRUE(indiv.isValid()) << "Individual should be valid";

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    Metrics::MetricMap map(metricTemplate);

    ASSERT_NO_THROW(problem.extractMetrics(indiv, map, {0, 1})) << "Metric extraction without metrics should not throw";
}

TEST(ReinforcementProblemTest, extractOneMetric)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<size_t>(1);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));

    ASSERT_TRUE(indiv.isValid()) << "Individual should be valid";

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::RewardsMetric>());
    Metrics::MetricMap map(metricTemplate);

    ASSERT_NO_THROW(problem.extractMetrics(indiv, map, {0, 1})) << "Reward metric extraction failed";

    std::map<uint64_t, const Metrics::RewardsMetric*> metrics = map.getMetricValues<Metrics::RewardsMetric>(Metrics::RewardsMetric::staticHash());

    ASSERT_EQ(metrics.size(), 2) << "Should have two reward metrics";

    ASSERT_TRUE(metrics.find(0) != metrics.end()) << "Should have hash 0";
    ASSERT_TRUE(metrics.find(1) != metrics.end()) << "Should have hash 1";

    ASSERT_NO_THROW(metrics.at(0)->getValue()) << "Getting reward metric at hash 0 failed";
    ASSERT_NO_THROW(metrics.at(1)->getValue()) << "Getting reward metric at hash 1 failed";
}


TEST(ReinforcementProblemTest, extractMultiMetric)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<size_t>(1);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));

    ASSERT_TRUE(indiv.isValid()) << "Individual should be valid";

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::RewardsMetric>());
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::InputMetric>());
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::OutputMetric>());
    Metrics::MetricMap map(metricTemplate);

    ASSERT_NO_THROW(problem.extractMetrics(indiv, map, {0, 1})) << "Reward metric extraction failed";

    std::map<uint64_t, const Metrics::RewardsMetric*> metrics = map.getMetricValues<Metrics::RewardsMetric>(Metrics::RewardsMetric::staticHash());

    ASSERT_EQ(metrics.size(), 2) << "Should have two reward metrics";

    ASSERT_TRUE(metrics.find(0) != metrics.end()) << "Should have hash 0";
    ASSERT_TRUE(metrics.find(1) != metrics.end()) << "Should have hash 1";

    ASSERT_NO_THROW(metrics.at(0)->getValue()) << "Getting reward metric at hash 0 failed";
    ASSERT_NO_THROW(metrics.at(1)->getValue()) << "Getting reward metric at hash 1 failed";
    
    std::map<uint64_t, const Metrics::OutputMetric*> outputMetrics = map.getMetricValues<Metrics::OutputMetric>(Metrics::OutputMetric::staticHash());
    ASSERT_EQ(outputMetrics.size(), 2) << "Should have two metrics with two hash";

    ASSERT_TRUE(outputMetrics.find(0) != outputMetrics.end()) << "Should have hash 0";
    ASSERT_TRUE(outputMetrics.find(1) != outputMetrics.end()) << "Should have hash 1";

    ASSERT_GT(outputMetrics.at(0)->getOutputs().size(), 1) << "Size of output should be more than 1 for reinforcement";
    ASSERT_GT(outputMetrics.at(1)->getOutputs().size(), 1) << "Size of output should be more than 1 for reinforcement";
    
    ASSERT_EQ(outputMetrics.at(0)->getOutputs().at(0), Data::DataValue::scalar<size_t>(1)) << "Values should be equal";
    ASSERT_EQ(outputMetrics.at(1)->getOutputs().at(0), Data::DataValue::scalar<size_t>(1)) << "Values should be equal";
    
    std::map<uint64_t, const Metrics::InputMetric*> inputMetrics = map.getMetricValues<Metrics::InputMetric>(Metrics::InputMetric::staticHash());
    ASSERT_EQ(inputMetrics.size(), 2) << "Should have two metrics with two hash";

    ASSERT_TRUE(inputMetrics.find(0) != inputMetrics.end()) << "Should have hash 0";
    ASSERT_TRUE(inputMetrics.find(1) != inputMetrics.end()) << "Should have hash 1";

    ASSERT_GT(inputMetrics.at(0)->getInputs().size(), 1) << "Size of input should be more than 1 for reinforcement";
    ASSERT_GT(inputMetrics.at(1)->getInputs().size(), 1) << "Size of input should be more than 1 for reinforcement";

    ASSERT_EQ(inputMetrics.at(0)->getInputs().at(0).size(), 2) << "Dataset should have only one source";
    ASSERT_EQ(inputMetrics.at(1)->getInputs().at(0).size(), 2) << "Dataset should have only one source";

    ASSERT_EQ(inputMetrics.at(0)->getInputs().at(0).at(0), Data::DataValue::array1d<int[3]>({1, 2, 3})) << "Values should be equal";
    ASSERT_EQ(inputMetrics.at(0)->getInputs().at(0).at(1), Data::DataValue::scalar<double>(21.0)) << "Values should be equal";
    ASSERT_EQ(inputMetrics.at(1)->getInputs().at(0).at(0), Data::DataValue::array1d<int[3]>({1, 2, 3})) << "Values should be equal";
    ASSERT_EQ(inputMetrics.at(1)->getInputs().at(0).at(1), Data::DataValue::scalar<double>(21.0)) << "Values should be equal";
}

TEST(RewardsMetricTest, Constructor)
{
    Metrics::RewardsMetric* metric = nullptr;

    ASSERT_NO_THROW(metric = new Metrics::RewardsMetric()) << "Construction failed";
    ASSERT_NO_THROW(metric->cloneEmptyPtr()) << "Cloning empty metric failed";

    ASSERT_NO_THROW(delete metric) << "Destruction failed";
}

TEST(RewardsMetricTest, staticHash)
{
    Metrics::RewardsMetric metric;
    ASSERT_EQ(metric.hash(), Metrics::RewardsMetric::staticHash()) << "Hash should be equal to staticHash";
}

TEST(RewardsMetricTest, extract)
{
    std::shared_ptr<Evaluation::ReinforcementEnvironment> environment = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(environment);
    Metrics::RewardsMetric metric;


    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<size_t>(1);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));

    environment->reset();

    double expectedReward = environment->getLastReward();

    ASSERT_NO_THROW(metric.extractBeforeExecution(0, indiv, environment->getDataSources(), problem)) << "Extracting the reward before execution failed";
    ASSERT_EQ(metric.getValue(), expectedReward) << "Score should contain the environment reward";

    ASSERT_NO_THROW(metric.extractBeforeExecution(0, indiv, environment->getDataSources(), problem)) << "Extracting the reward before execution failed";
    ASSERT_EQ(metric.getValue(), expectedReward * 2) << "Score should contain the environment reward";

    
    ASSERT_NO_THROW(metric.extractionEnd(0, indiv, problem)) << "Extracting the reward at the end of the episode failed";
    ASSERT_EQ(metric.getValue(), expectedReward * 3) << "Score should contain the environment reward";

    
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem wrongProblem(dataSet);

    ASSERT_THROW(metric.extractBeforeExecution(0, indiv, wrongProblem.getInputsAt(0), wrongProblem), std::runtime_error) << "Extracting before execution should fail with a non-reinforcement problem";

    ASSERT_THROW(metric.extractionEnd(0, indiv, wrongProblem), std::runtime_error) << "Extraction at the end should fail with a non-reinforcement problem";
}

TEST(RewardsMetricTest, toString)
{
    Metrics::RewardsMetric metric;

    ASSERT_NO_THROW(metric.toString()) << "Converting metric to string failed";
}

TEST(ReinforcementProblemTest, environmentThatCannotBeCopied)
{
    Evaluation::ReinforcementProblem problem(std::make_shared<GameWithoutCopy>());
    EXPECT_FALSE(problem.isCopyable());
    EXPECT_THROW(problem.cloneUniquePtr(), std::runtime_error);

    // By default, a problem cannot be copied.
    EXPECT_FALSE(problem.Evaluation::Problem::isCopyable());
    EXPECT_EQ(problem.Evaluation::Problem::cloneUniquePtr(), nullptr);
}

TEST(ReinforcementProblemTest, test)
{
    auto environment = std::make_shared<ThreeActionsEnvironment>();
    Evaluation::ReinforcementProblem problem(environment, 5);
    Individual indiv = createConstantIndividual(problem, Data::DataValue::scalar<size_t>(2));

    // Each episode is three actions rewarded by 2.
    EXPECT_EQ(problem.test(indiv, 4), 6.0) << "The score should be the average sum of rewards of the episodes";
    EXPECT_EQ(environment->resetSeeds, problem.computeEvaluationHashes(4, 0, Evaluation::Mode::TESTING, 5)) << "The episodes should be the testing episodes";
    EXPECT_EQ(environment->nbRenders, 0) << "The environment should not be rendered without render";

    EXPECT_THROW(problem.test(indiv, 0), std::invalid_argument) << "Testing on no episode should throw";
}

TEST(ReinforcementProblemTest, testWithRender)
{
    auto environment = std::make_shared<ThreeActionsEnvironment>();
    Evaluation::ReinforcementProblem problem(environment);
    Individual indiv = createConstantIndividual(problem, Data::DataValue::scalar<size_t>(2));

    EXPECT_EQ(problem.test(indiv, 2, true), 6.0) << "Rendering should not change the score";
    EXPECT_EQ(environment->nbRenders, 2 * 4) << "The environment should be rendered after each reset and after each action";

    // The stick game does not override render.
    Evaluation::ReinforcementProblem stickProblem(std::make_shared<StickGameWithOpponent>());
    Individual stickIndiv = createConstantIndividual(stickProblem, Data::DataValue::scalar<size_t>(1));
    EXPECT_THROW(stickProblem.test(stickIndiv, 1, true), std::runtime_error) << "Testing with render should throw when the environment cannot be rendered";
    EXPECT_NO_THROW(stickProblem.test(stickIndiv, 1)) << "Testing without render should not need render";
}
