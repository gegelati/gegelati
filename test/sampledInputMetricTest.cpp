#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "evaluation/evaluate.h"
#include "evaluation/predictionProblem.h"
#include "evaluation/reinforcementProblem.h"
#include "metrics/inputMetric.h"
#include "metrics/sampledInputMetric.h"

#include "learn/dataSetExamples.h"
#include "learn/fakeRepresentation.h"
#include "learn/stickGameWithOpponent.h"

class SampledInputMetricTest : public ::testing::Test {
  protected:
    std::shared_ptr<Evaluation::PredictionProblem> problem;
    std::shared_ptr<const Individual> individual;

    void SetUp() override {
        problem = std::make_shared<Evaluation::PredictionProblem>(createSmallDataSet());
        auto rep = std::make_shared<Representations::FakeRepresentation>(problem->getInputDimensions(), problem->getOutputDimension());
        individual = std::make_shared<Individual>(rep, GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0})));
    }

    /// The inputs of a step: its number, as a double.
    static std::vector<Data::DataValue> stepInputs(size_t step) {
        std::vector<Data::DataValue> inputs;
        inputs.push_back(Data::DataValue::scalar<double>((double)step));
        return inputs;
    }

    /// Extracts the inputs 0, 1... nbSteps - 1 (one double each) in an evaluation with the given hash.
    void extractSteps(Metrics::Metric& metric, uint64_t hash, size_t nbSteps) const {
        for(size_t step = 0; step < nbSteps; step++) {
            metric.extractBeforeExecution(hash, *individual, stepInputs(step), *problem);
        }
    }

    /// The recorded steps, read from the input of each step.
    static std::vector<double> recordedSteps(const Metrics::InputMetric& metric) {
        std::vector<double> steps;
        for(const std::vector<Data::DataValue>& inputs: metric.getInputs()) {
            steps.push_back(inputs.at(0).getScalar<double>());
        }
        return steps;
    }
};

TEST_F(SampledInputMetricTest, constructorChecksTheProbability) {
    EXPECT_THROW(Metrics::SampledInputMetric(0.0, 10), std::invalid_argument);
    EXPECT_THROW(Metrics::SampledInputMetric(-0.5, 10), std::invalid_argument);
    EXPECT_THROW(Metrics::SampledInputMetric(1.5, 10), std::invalid_argument);
    EXPECT_THROW(Metrics::SampledInputMetric(std::numeric_limits<double>::quiet_NaN(), 10), std::invalid_argument);

    Metrics::SampledInputMetric metric(0.25, 10);
    EXPECT_EQ(metric.getProbability(), 0.25);
    EXPECT_EQ(metric.getMaxInputs(), 10U);
    EXPECT_NO_THROW(Metrics::SampledInputMetric(1.0, 0));
}

TEST_F(SampledInputMetricTest, hashOfInputMetric) {
    Metrics::SampledInputMetric metric(0.5, 3);
    EXPECT_EQ(metric.hash(), Metrics::InputMetric::staticHash());

    // In a template, it takes the place of the InputMetric.
    Metrics::MetricMapTemplate metricTemplate;
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(0.5, 3));
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::InputMetric>());
    EXPECT_EQ(metricTemplate.size(), 1U);
    EXPECT_NE(dynamic_cast<const Metrics::SampledInputMetric*>(metricTemplate.emptyMetrics.at(Metrics::InputMetric::staticHash()).get()), nullptr);
}

TEST_F(SampledInputMetricTest, cloneEmptyPtr) {
    Metrics::SampledInputMetric metric(0.5, 3);
    extractSteps(metric, 1, 10);
    ASSERT_FALSE(metric.getInputs().empty());

    std::unique_ptr<Metrics::Metric> clone = metric.cloneEmptyPtr();
    const Metrics::SampledInputMetric* sampledClone = dynamic_cast<const Metrics::SampledInputMetric*>(clone.get());
    ASSERT_NE(sampledClone, nullptr);
    EXPECT_EQ(sampledClone->getProbability(), 0.5);
    EXPECT_EQ(sampledClone->getMaxInputs(), 3U);
    EXPECT_TRUE(sampledClone->getInputs().empty());
}

TEST_F(SampledInputMetricTest, recordsEveryStepWithoutMaximum) {
    Metrics::SampledInputMetric metric(1.0, 0);
    extractSteps(metric, 1, 10);
    EXPECT_EQ(recordedSteps(metric), (std::vector<double>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
}

TEST_F(SampledInputMetricTest, queueKeepsTheMostRecentInputs) {
    Metrics::SampledInputMetric metric(1.0, 3);
    extractSteps(metric, 1, 2);
    EXPECT_EQ(recordedSteps(metric), (std::vector<double>{0, 1}));
    extractSteps(metric, 1, 10);
    EXPECT_EQ(recordedSteps(metric), (std::vector<double>{7, 8, 9}));
}

TEST_F(SampledInputMetricTest, probabilityOfRecording) {
    Metrics::SampledInputMetric metric(0.25, 0);
    extractSteps(metric, 1, 4000);
    const std::vector<double> steps = recordedSteps(metric);
    EXPECT_GT(steps.size(), 800U);
    EXPECT_LT(steps.size(), 1200U);

    // The recorded steps keep their order.
    for(size_t idx = 1; idx < steps.size(); idx++) {
        EXPECT_LT(steps.at(idx - 1), steps.at(idx));
    }
}

TEST_F(SampledInputMetricTest, drawsSeededWithTheHash) {
    // The same evaluation records the same inputs.
    Metrics::SampledInputMetric first(0.5, 0);
    Metrics::SampledInputMetric second(0.5, 0);
    extractSteps(first, 42, 200);
    extractSteps(second, 42, 200);
    EXPECT_EQ(recordedSteps(first), recordedSteps(second));

    // Another evaluation records other inputs.
    Metrics::SampledInputMetric other(0.5, 0);
    extractSteps(other, 43, 200);
    EXPECT_NE(recordedSteps(first), recordedSteps(other));

    // The generator is seeded once, at the first step: the hash of the next steps does not change the draws.
    Metrics::SampledInputMetric seededOnce(0.5, 0);
    for(size_t step = 0; step < 200; step++) {
        seededOnce.extractBeforeExecution((step == 0) ? 42 : 43, *individual, stepInputs(step), *problem);
    }
    EXPECT_EQ(recordedSteps(seededOnce), recordedSteps(first));

    // A clone is not seeded: it draws again from the hash of its first step.
    std::unique_ptr<Metrics::Metric> clone = first.cloneEmptyPtr();
    extractSteps(*clone, 42, 200);
    EXPECT_EQ(recordedSteps(dynamic_cast<const Metrics::InputMetric&>(*clone)), recordedSteps(first));
}

TEST_F(SampledInputMetricTest, readAsInputMetricInAnEvaluation) {
    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem rlProblem(le);
    auto rep = std::make_shared<Representations::FakeRepresentation>(rlProblem.getInputDimensions(), rlProblem.getOutputDimension());
    rep->output = Data::DataValue::scalar<size_t>(1);
    std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep, GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0})));

    auto metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    metricTemplate->addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(1.0, 2));
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> results =
        Evaluation::evaluateIndividuals({indiv}, rlProblem, metricTemplate, 2, 0, Evaluation::Mode::TESTING);

    // One metric per episode, read as an InputMetric, with at most 2 inputs (the episodes have more steps).
    std::map<uint64_t, const Metrics::InputMetric*> inputMetrics =
        results.at(indiv->getIndividualID())->getMetricValues<Metrics::InputMetric>(Metrics::InputMetric::staticHash());
    ASSERT_EQ(inputMetrics.size(), 2U);
    for(const auto& [hash, inputMetric]: inputMetrics) {
        EXPECT_EQ(inputMetric->getInputs().size(), 2U);
    }
}
