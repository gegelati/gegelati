#include <gtest/gtest.h>

#include "evaluation/predictionProblem.h"
#include "evaluation/reinforcementProblem.h"
#include "metrics/predictionMetric.h"
#include "metrics/inputMetric.h"
#include "metrics/outputMetric.h"

#include "learn/stickGameWithOpponent.h"
#include "learn/fakeRepresentation.h"
#include "learn/dataSetExamples.h"

TEST(PredictionProblemTest, Constructor) 
{
    Evaluation::PredictionProblem* p = nullptr;
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();

    ASSERT_NO_THROW(p = new Evaluation::PredictionProblem(dataSet)) << "Construction failed";

    ASSERT_NO_THROW(delete p) << "Destruction failed";
}

TEST(PredictionProblemTest, dimensions) 
{
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem problem(dataSet);

    ASSERT_NO_THROW(problem.getInputDimensions())  << "Getting dimension failed";
    ASSERT_NO_THROW(problem.getOutputDimension())  << "Getting dimension failed";

    ASSERT_EQ(problem.getInputDimensions().at(0), dataSet->getInputDimensions().at(0));
    ASSERT_EQ(problem.getInputDimensions().size(), 1);
    ASSERT_EQ(problem.getOutputDimension(), dataSet->getOutputDimension());

    ASSERT_NO_THROW(problem.summary());
}

TEST(PredictionProblemTest, name)
{
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    ASSERT_EQ(Evaluation::PredictionProblem(dataSet).getName(), "PredictionProblem");

    Evaluation::PredictionProblem problem(dataSet, nullptr, nullptr, 3, "SmallDataSet");
    ASSERT_EQ(problem.getName(), "SmallDataSet");
    ASSERT_TRUE(problem.isCopyable());
    ASSERT_EQ(problem.cloneUniquePtr()->getName(), "SmallDataSet") << "A clone keeps the name";
}

TEST(PredictionProblemTest, seed) 
{
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem problem(dataSet);
    ASSERT_EQ(problem.getProblemSeed(), 0);

    Evaluation::PredictionProblem problem1(dataSet, nullptr, nullptr, 3);
    ASSERT_EQ(problem1.getProblemSeed(), 3);
}
TEST(PredictionMetricTest, Constructor) 
{
    Metrics::PredictionMetric* metric = nullptr;

    ASSERT_NO_THROW(metric = new Metrics::PredictionMetric()) << "Construction failed";
    ASSERT_NO_THROW(metric->cloneEmptyPtr()) << "Construction failed";

    ASSERT_NO_THROW(delete metric) << "Destruction failed";
}

TEST(PredictionMetricTest, staticHash) 
{
    Metrics::PredictionMetric metric;
    ASSERT_EQ(metric.hash(), Metrics::PredictionMetric::staticHash())<< "Hash should be equals";
}

TEST(PredictionMetricTest, extractAfterExecution) {
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem problem(dataSet);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));

    Metrics::PredictionMetric metric;
    ASSERT_NO_THROW(metric.extractAfterExecution(0, indiv, Data::DataValue::scalar<int>(0), problem)) << "Fail to extract metric";
    ASSERT_EQ(metric.getValue(), 1) << "Accuracy should be 1";
    ASSERT_EQ(metric.getPairs().size(), 1);

    ASSERT_NO_THROW(metric.extractAfterExecution(0, indiv, Data::DataValue::scalar<int>(1), problem)) << "Fail to extract metric";
    ASSERT_EQ(metric.getValue(), 0.5) << "Accuracy should be 1/2";

    ASSERT_NO_THROW(metric.extractAfterExecution(0, indiv, Data::DataValue::scalar<double>(0), problem)) << "Fail to extract metric";
    ASSERT_NEAR(metric.getValue(), 1.0 / 3.0, 1e-9) << "Accuracy should be 1/3";

    ASSERT_NO_THROW(metric.extractAfterExecution(1, indiv, Data::DataValue::scalar<int>(1), problem)) << "Fail to extract metric";
    ASSERT_EQ(metric.getValue(), 0.5) << "Accuracy should be 2/4";

    ASSERT_EQ(metric.getPairs().size(), 4);
    ASSERT_EQ(metric.getPairs().at(1).first, Data::DataValue::scalar<int>(1));
    ASSERT_EQ(metric.getPairs().at(1).second, Data::DataValue::scalar<int>(0));

    ASSERT_NO_THROW(metric.toString()) << "Fail to print metric";

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem fakeProblem(le);
    ASSERT_THROW(metric.extractAfterExecution(0, indiv, Data::DataValue::scalar<int>(1), fakeProblem), std::runtime_error) << "Should fail with wrong problem";

}


TEST(PredictionProblemTest, extractNoMetric) {
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem problem(dataSet);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<int>(0);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));
    ASSERT_TRUE(indiv.isValid()) << "Should be valid";

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    Metrics::MetricMap map(metricTemplate);

    ASSERT_NO_THROW(problem.extractMetrics(indiv, map, {0, 1}));
}

TEST(PredictionProblemTest, extractOneMetric) {

    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem problem(dataSet);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<int>(0);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));
    ASSERT_TRUE(indiv.isValid()) << "Should be valid";

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::PredictionMetric>());
    Metrics::MetricMap map(metricTemplate);

    ASSERT_NO_THROW(problem.extractMetrics(indiv, map, {0, 1}));
    
    std::map<uint64_t, const Metrics::PredictionMetric*> metrics = map.getMetricValues<Metrics::PredictionMetric>(Metrics::PredictionMetric::staticHash());
    ASSERT_EQ(metrics.size(), 1) << "Should have a single metric for the whole loop";

    const Metrics::PredictionMetric* metric = metrics.begin()->second;
    ASSERT_EQ(metric->getValue(), 0.5) << "Accuracy should be 0.5";
    ASSERT_EQ(metric->getPairs().size(), 2);
}

TEST(PredictionProblemTest, extractMultiMetrics) {

    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();

    Evaluation::PredictionProblem problem(dataSet);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<int>(0);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));
    ASSERT_TRUE(indiv.isValid()) << "Should be balid";

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::PredictionMetric>());
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::InputMetric>());
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::OutputMetric>());
    Metrics::MetricMap map(metricTemplate);

    ASSERT_NO_THROW(problem.extractMetrics(indiv, map, {0, 1}));
    
    std::map<uint64_t, const Metrics::PredictionMetric*> predictionMetrics = map.getMetricValues<Metrics::PredictionMetric>(Metrics::PredictionMetric::staticHash());
    ASSERT_EQ(predictionMetrics.size(), 1) << "Should have a single metric for the whole loop";
    ASSERT_EQ(predictionMetrics.begin()->second->getValue(), 0.5) << "Accuracy should be 0.5";
    ASSERT_EQ(predictionMetrics.begin()->second->getPairs().size(), 2);
    
    std::map<uint64_t, const Metrics::OutputMetric*> outputMetrics = map.getMetricValues<Metrics::OutputMetric>(Metrics::OutputMetric::staticHash());
    ASSERT_EQ(outputMetrics.size(), 1) << "Should have a single metric for the whole loop";
    const auto& outputs = outputMetrics.begin()->second->getOutputs();
    ASSERT_EQ(outputs.size(), 2) << "One output per hash";
    ASSERT_EQ(outputs.at(0), Data::DataValue::scalar<int>(0)) << "Values should be equal";
    ASSERT_EQ(outputs.at(1), Data::DataValue::scalar<int>(0)) << "Values should be equal";
    
    std::map<uint64_t, const Metrics::InputMetric*> inputMetrics = map.getMetricValues<Metrics::InputMetric>(Metrics::InputMetric::staticHash());
    ASSERT_EQ(inputMetrics.size(), 1) << "Should have a single metric for the whole loop";
    const auto& inputs = inputMetrics.begin()->second->getInputs();
    ASSERT_EQ(inputs.size(), 2) << "One input set per hash";
    ASSERT_EQ(inputs.at(0).size(), 1) << "Dataset should have only one source";
    ASSERT_EQ(inputs.at(0).at(0), Data::DataValue::array1d<int[2]>({1, 2})) << "Values should be equal";
    ASSERT_EQ(inputs.at(1).at(0), Data::DataValue::array1d<int[2]>({3, 4})) << "Values should be equal";
}

TEST(PredictionProblemTest, noDataToEvaluateOn)
{
    // The small dataset only has training data: sampling validation data must fail with an error, not divide by zero.
    std::shared_ptr<Evaluation::DataSet> dataSet = createSmallDataSet();
    Evaluation::PredictionProblem problem(dataSet);
    EXPECT_NO_THROW(problem.computeEvaluationHashes(3, 0, Evaluation::Mode::TRAINING, 0));
    EXPECT_THROW(problem.computeEvaluationHashes(3, 0, Evaluation::Mode::VALIDATION, 0), std::runtime_error);
    EXPECT_NO_THROW(problem.computeEvaluationHashes(0, 0, Evaluation::Mode::VALIDATION, 0)) << "Nothing is sampled";
}

TEST(PredictionProblemTest, samplesAreDrawnOnce)
{
    std::shared_ptr<Evaluation::DataSet> dataSet = std::make_shared<Evaluation::DataSet>(
        std::vector<Dimensions::Requirement>{Dimensions::Requirement(Data::DataType::type<int>())}, Dimensions::Requirement(Data::DataType::type<int>()));
    for(int idx = 0; idx < 1000; idx++) {
        std::vector<Data::DataValue> inputs;
        inputs.push_back(Data::DataValue::scalar<int>(idx));
        dataSet->addData(std::move(inputs), Data::DataValue::scalar<int>(idx));
    }
    Evaluation::PredictionProblem problem(dataSet);

    const std::set<uint64_t> hashes = problem.computeEvaluationHashes(500, 1, Evaluation::Mode::TRAINING, 0);
    EXPECT_EQ(hashes.size(), 500U) << "No sample is drawn twice";
    EXPECT_LT(*hashes.rbegin(), 1000U);
    EXPECT_EQ(hashes, problem.computeEvaluationHashes(500, 1, Evaluation::Mode::TRAINING, 0)) << "The draw is deterministic";
    EXPECT_NE(hashes, problem.computeEvaluationHashes(500, 2, Evaluation::Mode::TRAINING, 0)) << "The samples change at each generation";

    EXPECT_EQ(problem.computeEvaluationHashes(1000, 1, Evaluation::Mode::TRAINING, 0).size(), 1000U) << "The whole dataset";
    EXPECT_EQ(problem.computeEvaluationHashes(5000, 1, Evaluation::Mode::TRAINING, 0).size(), 1000U) << "More samples than the dataset has";
}

TEST(PredictionProblemTest, oneDataSetPerMode)
{
    // Three training samples, then three validation samples, then three testing samples.
    std::shared_ptr<Evaluation::DataSet> validationData = createSmallDataSet();
    validationData->setOutputAt(0, Data::DataValue::scalar<int>(10));
    std::shared_ptr<Evaluation::DataSet> testingData = createSmallDataSet();
    testingData->setOutputAt(0, Data::DataValue::scalar<int>(20));
    Evaluation::PredictionProblem problem(createSmallDataSet(), validationData, testingData);

    EXPECT_EQ(problem.computeEvaluationHashes(3, 0, Evaluation::Mode::TRAINING, 0), (std::set<uint64_t>{0, 1, 2}));
    EXPECT_EQ(problem.computeEvaluationHashes(3, 0, Evaluation::Mode::VALIDATION, 0), (std::set<uint64_t>{3, 4, 5}));
    EXPECT_EQ(problem.computeEvaluationHashes(3, 0, Evaluation::Mode::TESTING, 0), (std::set<uint64_t>{6, 7, 8}));
    EXPECT_EQ(problem.getOutputAt(0), Data::DataValue::scalar<int>(0));
    EXPECT_EQ(problem.getOutputAt(3), Data::DataValue::scalar<int>(10));
    EXPECT_EQ(problem.getOutputAt(6), Data::DataValue::scalar<int>(20));
    EXPECT_THROW(problem.getInputsAt(9), std::runtime_error);
    EXPECT_THROW(problem.getOutputAt(9), std::runtime_error);
    EXPECT_EQ(problem.getDetails(), "PredictionProblem(3 training, 3 validation, 3 testing samples)");

    // The datasets must have the same dimensions.
    std::shared_ptr<Evaluation::DataSet> otherData = std::make_shared<Evaluation::DataSet>(
        std::vector<Dimensions::Requirement>{Dimensions::Requirement(Data::DataType::type<int>())}, Dimensions::Requirement(Data::DataType::type<int>()));
    EXPECT_THROW(Evaluation::PredictionProblem(createSmallDataSet(), otherData), std::runtime_error);
}

TEST(PredictionProblemTest, test)
{
    // Always predicting 0 is right on one training sample out of three, and on two testing samples out of three.
    std::shared_ptr<Evaluation::DataSet> testingData = createSmallDataSet();
    testingData->setOutputAt(1, Data::DataValue::scalar<int>(0));
    Evaluation::PredictionProblem problem(createSmallDataSet(), nullptr, testingData);

    auto rep = std::make_shared<Representations::FakeRepresentation>(problem.getInputDimensions(), problem.getOutputDimension());
    rep->output = Data::DataValue::scalar<int>(0);
    std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0}));
    Individual indiv(rep, std::move(genotype));

    EXPECT_NEAR(problem.test(indiv, 3), 2.0 / 3.0, 1e-9) << "The score should be the accuracy on the testing data";
    EXPECT_THROW(problem.test(indiv, 3, true), std::runtime_error) << "A prediction problem cannot be rendered";
    EXPECT_THROW(Evaluation::PredictionProblem(createSmallDataSet()).test(indiv, 3), std::runtime_error) << "Testing should throw without testing data";
}
