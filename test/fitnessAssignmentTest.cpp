#include <gtest/gtest.h>

#include "fitnessAssignment/assigner.h"
#include "fitnessAssignment/classificationF1Assigner.h"
#include "fitnessAssignment/defaultAssigner.h"

#include "metrics/scalarMetric.h"

#include "learn/fakeRepresentation.h"
#include "learn/stickGameWithOpponent.h"
#include "evaluation/predictionProblem.h"
#include "evaluation/reinforcementProblem.h"
#include "util/counterReset.h"

class FakeMetric: public Metrics::ScalarMetric {
    public:
    FakeMetric(double score) {this->values[0] = score;};
    std::unique_ptr<Metric> cloneEmptyPtr() const override {return std::make_unique<FakeMetric>(this->values[0]);};
    std::string toString(std::string prefix = "") const override {return "";};
};

TEST(FitnessAssignmentTest, Constructor) 
{
    FitnessAssignment::Assigner* assigner = nullptr;

    ASSERT_NO_THROW(assigner = new FitnessAssignment::DefaultAssigner(0)) << "Constructor of DefaultAssigner failed.";

    ASSERT_NO_THROW(delete assigner) << "Destructor of DefaultAssigner failed.";
}

TEST(FitnessAssignmentTest, assignFitness)
{
    CounterReset::counterReset();
    FitnessAssignment::DefaultAssigner assigner(std::make_unique<FakeMetric>(0.0)->hash());
    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;
    
    // Create 200 individuals with scores 0, 1, 2, ..., 199.
    for(size_t idx = 0; idx < 200; idx++) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeMetric>(double(idx)));
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(0, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_NO_THROW(assigner.assignFitness(mapResults)) << "Assigning fitness failed";


    std::map<uint64_t, double> fitnessAssigned = assigner.assignFitness(mapResults);
    auto it = fitnessAssigned.begin();
    for(size_t idx = 0; idx < 200; idx++) {
        EXPECT_EQ(it->first, idx) << "ID should be the same";
        EXPECT_EQ(it->second, double(idx)) << "ID should be the same";

        it++;
    }
}

TEST(FitnessAssignmentTest, individualWithoutMetric)
{
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> metrics;
    metrics.emplace(3, std::make_unique<Metrics::MetricMap>(std::make_shared<Metrics::MetricMapTemplate>()));

    EXPECT_THROW(FitnessAssignment::DefaultAssigner(0).assignFitness(metrics), std::runtime_error);
    EXPECT_EQ(FitnessAssignment::ClassificationF1Assigner().assignFitness(metrics), (std::map<uint64_t, double>{{3, 0.0}})) << "Nothing was predicted";
}

TEST(FitnessAssignmentTest, classificationF1)
{
    // Three samples, of the classes 0, 0 and 1.
    auto dataSet = std::make_shared<Evaluation::DataSet>(std::vector<Dimensions::Requirement>{}, Dimensions::Requirement(Data::DataType::type<size_t>()));
    for(size_t target: {0, 0, 1}) {
        dataSet->addData({}, Data::DataValue::scalar<size_t>(target));
    }
    Evaluation::PredictionProblem problem(dataSet);

    // The second sample is predicted in the class 1.
    Individual individual(std::make_shared<Representations::FakeRepresentation>());
    auto metricMap = std::make_unique<Metrics::MetricMap>(std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::PredictionMetric>()));
    metricMap->extractAfterExecution(0, individual, Data::DataValue::scalar<size_t>(0), problem);
    metricMap->extractAfterExecution(1, individual, Data::DataValue::scalar<size_t>(1), problem);
    metricMap->extractAfterExecution(2, individual, Data::DataValue::scalar<size_t>(1), problem);
    metricMap->extractionEnd(0, individual, problem);
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> metrics;
    metrics.emplace(3, std::move(metricMap));

    // Class 0: precision 1 and recall 1/2. Class 1: precision 1/2 and recall 1. The F1 score of both is 2/3.
    EXPECT_DOUBLE_EQ(FitnessAssignment::ClassificationF1Assigner().assignFitness(metrics).at(3), 2.0 / 3.0);
}
