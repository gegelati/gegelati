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
    EXPECT_EQ(metric.getSeed(), 0U) << "The default seed is 0";
    EXPECT_EQ(Metrics::SampledInputMetric(0.25, 10, 7).getSeed(), 7U);
    EXPECT_NO_THROW(Metrics::SampledInputMetric(1.0, 0));
}

TEST_F(SampledInputMetricTest, hashOfSettings) {
    // The hash depends on the settings and the seed only.
    const uint64_t hash = Metrics::SampledInputMetric(0.5, 3).hash();
    EXPECT_EQ(Metrics::SampledInputMetric(0.5, 3).hash(), hash);
    EXPECT_EQ(Metrics::SampledInputMetric(0.5, 3, 0).hash(), hash);
    EXPECT_NE(Metrics::SampledInputMetric(0.25, 3).hash(), hash);
    EXPECT_NE(Metrics::SampledInputMetric(0.5, 4).hash(), hash);
    EXPECT_NE(Metrics::SampledInputMetric(0.5, 3, 1).hash(), hash);
    EXPECT_NE(Metrics::InputMetric::staticHash(), hash);

    // With a probability of 1 nothing is drawn: the seed changes nothing.
    EXPECT_EQ(Metrics::SampledInputMetric(1.0, 3, 1).hash(), Metrics::SampledInputMetric(1.0, 3).hash());

    // Recording every input is what an InputMetric does: same hash, whatever the seed.
    EXPECT_EQ(Metrics::SampledInputMetric(1.0, 0).hash(), Metrics::InputMetric::staticHash());
    EXPECT_EQ(Metrics::SampledInputMetric(1.0, 0, 7).hash(), Metrics::InputMetric::staticHash());
    EXPECT_NE(Metrics::SampledInputMetric(1.0, 3).hash(), Metrics::InputMetric::staticHash());

    // In a template, the same settings and seed are measured once, different settings, seeds and the InputMetric are all measured.
    Metrics::MetricMapTemplate metricTemplate;
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(0.5, 3));
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(0.5, 3));
    EXPECT_EQ(metricTemplate.size(), 1U);
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(0.5, 3, 1));
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(0.25, 3));
    metricTemplate.addRequiredMetric(std::make_unique<Metrics::InputMetric>());
    EXPECT_EQ(metricTemplate.size(), 4U);
    EXPECT_NE(dynamic_cast<const Metrics::SampledInputMetric*>(metricTemplate.emptyMetrics.at(hash).get()), nullptr);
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
    // The same evaluation of an individual records the same inputs.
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

TEST_F(SampledInputMetricTest, drawsSeededWithTheIndividual) {
    const std::shared_ptr<const Individual> firstIndividual = individual;
    auto rep = std::make_shared<Representations::FakeRepresentation>(problem->getInputDimensions(), problem->getOutputDimension());
    const std::shared_ptr<Individual> otherIndividual = std::make_shared<Individual>(
        rep, GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0})));
    ASSERT_NE(otherIndividual->getIndividualID(), firstIndividual->getIndividualID());

    // Two individuals record different inputs of the same evaluation.
    Metrics::SampledInputMetric first(0.5, 0);
    extractSteps(first, 42, 200);
    individual = otherIndividual;
    Metrics::SampledInputMetric other(0.5, 0);
    extractSteps(other, 42, 200);
    EXPECT_NE(recordedSteps(other), recordedSteps(first));

    // Only the ID matters: with the same one, the same inputs are recorded.
    otherIndividual->setIndividualID(firstIndividual->getIndividualID());
    Metrics::SampledInputMetric sameID(0.5, 0);
    extractSteps(sameID, 42, 200);
    EXPECT_EQ(recordedSteps(sameID), recordedSteps(first));
}

TEST_F(SampledInputMetricTest, drawsSeededWithTheSeed) {
    // With the same settings, two seeds record other inputs of the same evaluation.
    Metrics::SampledInputMetric seed0(0.5, 0);
    Metrics::SampledInputMetric seed1(0.5, 0, 1);
    Metrics::SampledInputMetric seed2(0.5, 0, 2);
    extractSteps(seed0, 42, 200);
    extractSteps(seed1, 42, 200);
    extractSteps(seed2, 42, 200);
    EXPECT_NE(recordedSteps(seed1), recordedSteps(seed0));
    EXPECT_NE(recordedSteps(seed2), recordedSteps(seed1));

    // The same seed records the same inputs, and a clone keeps the seed.
    Metrics::SampledInputMetric sameSeed(0.5, 0, 1);
    extractSteps(sameSeed, 42, 200);
    EXPECT_EQ(recordedSteps(sameSeed), recordedSteps(seed1));
    std::unique_ptr<Metrics::Metric> clone = seed1.cloneEmptyPtr();
    EXPECT_EQ(dynamic_cast<const Metrics::SampledInputMetric&>(*clone).getSeed(), 1U);
    extractSteps(*clone, 42, 200);
    EXPECT_EQ(recordedSteps(dynamic_cast<const Metrics::InputMetric&>(*clone)), recordedSteps(seed1));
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

    // One metric per episode, found by its hash and read as an InputMetric, with at most 2 inputs (the episodes have more steps).
    std::map<uint64_t, const Metrics::InputMetric*> inputMetrics =
        results.at(indiv->getIndividualID())->getMetricValues<Metrics::InputMetric>(Metrics::SampledInputMetric(1.0, 2).hash());
    ASSERT_EQ(inputMetrics.size(), 2U);
    for(const auto& [hash, inputMetric]: inputMetrics) {
        EXPECT_EQ(inputMetric->getInputs().size(), 2U);
    }
}
