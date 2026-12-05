
#include <gtest/gtest.h>

#include "fitnessAssignment/noveltySearchAssigner.h"
#include "metrics/vectorMetric.h"
#include "fitnessAssignment/noveltyDescriptors/averageVectorDescriptor.h"
#include "fitnessAssignment/noveltyDescriptors/scalarListDescriptor.h"

#include "learn/fakeRepresentation.h"
#include "learn/stickGameWithOpponent.h"
#include "evaluation/reinforcementProblem.h"
#include "util/counterReset.h"

#include <cmath>
#include <cstdlib>
#include <limits>

class FakeVectorMetric: public Metrics::VectorMetric {
    public:
    FakeVectorMetric(std::vector<double> values = {0.0}): Metrics::VectorMetric(2) {this->values = values;};
    std::unique_ptr<Metric> cloneEmptyPtr() const override {return std::make_unique<FakeVectorMetric>(this->values);};
    std::string toString(std::string prefix = "") const override {return "";};
};

class FakeScalarMetric: public Metrics::ScalarMetric {
    public:
    FakeScalarMetric(double value = 0.0) : Metrics::ScalarMetric() {this->values[0] = value;};
    std::unique_ptr<Metric> cloneEmptyPtr() const override {return std::make_unique<FakeScalarMetric>(this->values[0]);};
    std::string toString(std::string prefix = "") const override {return "";};
};

class FakeVectorMetric2: public Metrics::VectorMetric {
    public:
    FakeVectorMetric2(): Metrics::VectorMetric(2) {};
    std::unique_ptr<Metric> cloneEmptyPtr() const override {return std::make_unique<FakeVectorMetric2>();};
    std::string toString(std::string prefix = "") const override {return "";};
    void extractionEnd(
            const uint64_t& hash, const Individual& individual, 
            const Evaluation::Problem& problem) override {
                this->values.clear();
                for(size_t idx = 0; idx < hash; idx++) {
                    this->values.push_back(idx);
                }
                this->ranges.assign(hash, Constraints::NumericRange<double>::unbounded());
            }
};

/// Vector metric with bounded ranges
class BoundedVectorMetric: public Metrics::VectorMetric {
    public:
    BoundedVectorMetric(std::vector<double> values, std::vector<Constraints::NumericRange<double>> ranges): Metrics::VectorMetric(ranges) {this->values = values;};
    std::unique_ptr<Metric> cloneEmptyPtr() const override {return std::make_unique<BoundedVectorMetric>(this->values, this->ranges);};
    std::string toString(std::string prefix = "") const override {return "";};
};

/// Descriptor averaging a vector metric over the features (the metric is the one of the assigner using it).
std::shared_ptr<const Descriptors::Descriptor> averageOf() {
    return std::make_shared<Descriptors::AverageVectorDescriptor>();
}

/// Metric map of an individual with one feature (or more, one per extractionEnd) for a metric.
static std::unique_ptr<Metrics::MetricMap> makeMetricMap(std::unique_ptr<Metrics::Metric> metric, size_t nbFeatures)
{
    auto rep = std::make_shared<Representations::FakeRepresentation>();
    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);
    Individual indiv(rep);

    auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    mapTemplate->addRequiredMetric(std::move(metric));
    auto map = std::make_unique<Metrics::MetricMap>(mapTemplate);
    for(size_t feature = 0; feature < nbFeatures; feature++) {
        map->extractionEnd(feature, indiv, problem);
    }
    return map;
}

TEST(DescriptorTest, averageVectorDescriptor)
{
    const std::vector<Constraints::NumericRange<double>> ranges{Constraints::NumericRange<double>::between(0.0, 1.0), Constraints::NumericRange<double>::atLeast(2.0)};
    auto map = makeMetricMap(std::make_unique<BoundedVectorMetric>(std::vector<double>{1.0, 4.0}, ranges), 3);
    Descriptors::AverageVectorDescriptor descriptor;
    const uint64_t metricHash = BoundedVectorMetric({}, {}).hash();

    ASSERT_EQ(descriptor.compute(*map, metricHash), (std::vector<double>{1.0, 4.0}));
    ASSERT_EQ(descriptor.dimension(*map, metricHash), 2);
    const auto descriptorRanges = descriptor.ranges(*map, metricHash);
    ASSERT_EQ(descriptorRanges.size(), 2);
    ASSERT_EQ(descriptorRanges.at(0).minimum, 0.0);
    ASSERT_EQ(descriptorRanges.at(0).maximum, 1.0);
    ASSERT_EQ(descriptorRanges.at(1).minimum, 2.0);
    ASSERT_FALSE(descriptorRanges.at(1).maximum.has_value()) << "The range stays unbounded";
}

TEST(DescriptorTest, averageVectorDescriptorInvalidMetrics)
{
    Descriptors::AverageVectorDescriptor descriptor;
    const uint64_t metricHash = FakeVectorMetric2().hash();

    auto noMetric = makeMetricMap(std::make_unique<FakeVectorMetric2>(), 0);
    EXPECT_THROW(descriptor.compute(*noMetric, metricHash), std::runtime_error);
    EXPECT_THROW(descriptor.ranges(*noMetric, metricHash), std::runtime_error);

    // This metric has a different number of values for each feature.
    auto differentSizes = makeMetricMap(std::make_unique<FakeVectorMetric2>(), 2);
    EXPECT_THROW(descriptor.ranges(*differentSizes, metricHash), std::runtime_error);
}

TEST(DescriptorTest, scalarListDescriptor)
{
    auto map = makeMetricMap(std::make_unique<FakeScalarMetric>(0.3), 3);
    Descriptors::ScalarListDescriptor descriptor;
    const uint64_t metricHash = FakeScalarMetric().hash();

    ASSERT_EQ(descriptor.compute(*map, metricHash), (std::vector<double>{0.3, 0.3, 0.3}));
    ASSERT_EQ(descriptor.dimension(*map, metricHash), 3) << "One dimension per feature";
    for(const auto& range : descriptor.ranges(*map, metricHash)) {
        ASSERT_FALSE(range.minimum.has_value());
        ASSERT_FALSE(range.maximum.has_value());
    }
}

TEST(NoveltySearchTest, NullDescriptor)
{
    ASSERT_THROW(FitnessAssignment::NoveltySearchAssigner(2, nullptr, 0), std::invalid_argument);
}

TEST(NoveltySearchTest, Constructor)
{
    FitnessAssignment::Assigner* assigner;

    ASSERT_NO_THROW(assigner = new FitnessAssignment::NoveltySearchAssigner(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash())) << "Constructor of NoveltySearchAssigner failed.";

    ASSERT_NO_THROW(delete assigner) << "Destructor of NoveltySearchAssigner failed.";
}


TEST(NoveltySearchTest, computeDescriptors)
{
    CounterReset::counterReset();
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());

    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::vector<std::vector<double>> descriptorValues{{0.0}, {0.1}, {0.3}, {1.0}};
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;

    for(const std::vector<double>& value: descriptorValues) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeVectorMetric>(value));
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(0, *indiv, problem);
        map->extractionEnd(1, *indiv, problem);
        map->extractionEnd(2, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_NO_THROW(noveltySearch.computeDescriptors(mapResults)) << "Assigning fitness failed";
    std::map<uint64_t, std::vector<double>> descriptor = noveltySearch.computeDescriptors(mapResults);

    ASSERT_EQ(descriptor.size(), 4);
    
    ASSERT_NE(descriptor.find(0), descriptor.end());
    ASSERT_NE(descriptor.find(1), descriptor.end());
    ASSERT_NE(descriptor.find(2), descriptor.end());
    ASSERT_NE(descriptor.find(3), descriptor.end());

    ASSERT_EQ(descriptor.at(0).size(), 1);
    ASSERT_EQ(descriptor.at(1).size(), 1);
    ASSERT_EQ(descriptor.at(2).size(), 1);
    ASSERT_EQ(descriptor.at(3).size(), 1);

    ASSERT_NEAR(descriptor.at(0).at(0), 0.0, 0.00001);
    ASSERT_NEAR(descriptor.at(1).at(0), 0.1, 0.00001);
    ASSERT_NEAR(descriptor.at(2).at(0), 0.3, 0.00001);
    ASSERT_NEAR(descriptor.at(3).at(0), 1.0, 0.00001);
}

TEST(NoveltySearchTest, computeDescriptorsList)
{
    CounterReset::counterReset();
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, std::make_shared<Descriptors::ScalarListDescriptor>(), std::make_unique<FakeScalarMetric>()->hash());

    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::vector<double> descriptorValues{0.0, 0.1, 0.3, 1.0};
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;

    for(const double& value: descriptorValues) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeScalarMetric>(value));
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(0, *indiv, problem);
        map->extractionEnd(1, *indiv, problem);
        map->extractionEnd(2, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_NO_THROW(noveltySearch.computeDescriptors(mapResults)) << "Assigning fitness failed";
    std::map<uint64_t, std::vector<double>> descriptor = noveltySearch.computeDescriptors(mapResults);

    ASSERT_EQ(descriptor.size(), 4);
    
    ASSERT_NE(descriptor.find(0), descriptor.end());
    ASSERT_NE(descriptor.find(1), descriptor.end());
    ASSERT_NE(descriptor.find(2), descriptor.end());
    ASSERT_NE(descriptor.find(3), descriptor.end());

    ASSERT_EQ(descriptor.at(0).size(), 3);
    ASSERT_EQ(descriptor.at(1).size(), 3);
    ASSERT_EQ(descriptor.at(2).size(), 3);
    ASSERT_EQ(descriptor.at(3).size(), 3);

    for(size_t idx = 0; idx < 3; idx++) {
        ASSERT_NEAR(descriptor.at(0).at(idx), 0.0, 0.00001);
        ASSERT_NEAR(descriptor.at(1).at(idx), 0.1, 0.00001);
        ASSERT_NEAR(descriptor.at(2).at(idx), 0.3, 0.00001);
        ASSERT_NEAR(descriptor.at(3).at(idx), 1.0, 0.00001);
    }

}

TEST(NoveltySearchTest, computeDescriptorsInvalidMetrics1)
{
    CounterReset::counterReset();
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());

    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::vector<std::vector<double>> descriptorValues{{}, {1.0}};
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;

    for(const std::vector<double>& value: descriptorValues) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeVectorMetric>(value));
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(0, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_THROW(noveltySearch.computeDescriptors(mapResults), std::runtime_error) << "Assigning fitness should fail with empty descriptors";
}


TEST(NoveltySearchTest, computeDescriptorsInvalidMetrics2)
{
    CounterReset::counterReset();
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());

    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::vector<std::vector<double>> descriptorValues{{1.0}, {2.0, 3.0}};
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;

    for(const std::vector<double>& value: descriptorValues) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeVectorMetric>(value));
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(0, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_THROW(noveltySearch.computeDescriptors(mapResults), std::runtime_error) << "Assigning fitness should fail with different size of descriptors";
}

TEST(NoveltySearchTest, computeDescriptorsInvalidMetrics3)
{
    CounterReset::counterReset();
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric2>()->hash());

    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::vector<std::vector<double>> descriptorValues{{1.0}, {2.0, 3.0}};
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;

    bool first = true;
    for(const std::vector<double>& value: descriptorValues) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeVectorMetric2>());
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(10, *indiv, problem);
        map->extractionEnd(12, *indiv, problem);
        map->extractionEnd(14, *indiv, problem);
        map->extractionEnd(16, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_THROW(noveltySearch.computeDescriptors(mapResults), std::runtime_error) << "Assigning fitness should fail with different size of descriptors between features";
}


TEST(NoveltySearchTest, computeDistances) 
{
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());
    std::map<uint64_t, std::vector<double>> descriptorValues;
    descriptorValues.insert(std::make_pair(0, std::vector<double>({0.0})));
    descriptorValues.insert(std::make_pair(1, std::vector<double>({0.1})));
    descriptorValues.insert(std::make_pair(2, std::vector<double>({0.3})));
    descriptorValues.insert(std::make_pair(3, std::vector<double>({1.0})));

    ASSERT_NO_THROW(noveltySearch.computeDistances(descriptorValues)) << "computing distances failed";
    std::map<uint64_t, std::map<uint64_t, double>> distances = noveltySearch.computeDistances(descriptorValues);
    ASSERT_EQ(distances.size(), 4) << "Should be size 3";

    const std::array<std::array<size_t, 3>, 4> expectedIDs = {{
        {1, 2, 3},
        {0, 2, 3},
        {0, 1, 3},
        {0, 1, 2},
    }};
    const std::array<std::array<double, 3>, 4> expectedDistances = {{
        {0.1, 0.3, 1.0},
        {0.1, 0.2, 0.9},
        {0.3, 0.2, 0.7},
        {1.0, 0.9, 0.7},
    }};

    size_t idx = 0;
    for(auto it = distances.begin(); it != distances.end(); it++) {
        ASSERT_EQ(it->first, idx) << "Should be good index";
        ASSERT_EQ(it->second.size(), 3) << "Should be size 2";
        
        size_t idy = 0;
        for(auto itY = it->second.begin(); itY != it->second.end(); itY++) {
            EXPECT_EQ(itY->first, expectedIDs.at(idx).at(idy)) << "Should be good index";
            
            ASSERT_NEAR(itY->second, expectedDistances.at(idx).at(idy), 0.00001) << "Should be good Distance";
         
            idy++;
        }

        idx++;
    }
}

TEST(NoveltySearchTest, computeNeighborsTest)
{
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());

    uint64_t id0 = 0; uint64_t id1 = 1;
    uint64_t id2 = 2; uint64_t id3 = 3;

    std::map<uint64_t, std::map<uint64_t, double>> distances;
    distances[id0] = {{id1, 0.1}, {id2, 0.3}, {id3, 1.0}};
    distances[id1] = {{id0, 0.1}, {id2, 0.2}, {id3, 0.9}};
    distances[id2] = {{id0, 0.3}, {id1, 0.2}, {id3, 0.7}};
    distances[id3] = {{id0, 1.0}, {id1, 0.9}, {id2, 0.7}};


    ASSERT_NO_THROW(noveltySearch.computeNeighbors(distances)) << "computing neighbors failed";
    std::map<uint64_t, std::vector<uint64_t>> neighbors = noveltySearch.computeNeighbors(distances);

    ASSERT_EQ(neighbors.size(), 4);

    ASSERT_EQ(neighbors.at(id0).size(), 2);
    ASSERT_EQ(neighbors.at(id0).at(0), id1);
    ASSERT_EQ(neighbors.at(id0).at(1), id2);

    ASSERT_EQ(neighbors.at(id1).size(), 2);
    ASSERT_EQ(neighbors.at(id1).at(0), id0);
    ASSERT_EQ(neighbors.at(id1).at(1), id2);

    ASSERT_EQ(neighbors.at(id2).size(), 2);
    ASSERT_EQ(neighbors.at(id2).at(0), id1);
    ASSERT_EQ(neighbors.at(id2).at(1), id0);

    ASSERT_EQ(neighbors.at(id3).size(), 2);
    ASSERT_EQ(neighbors.at(id3).at(0), id2);
    ASSERT_EQ(neighbors.at(id3).at(1), id1);

    
    FitnessAssignment::NoveltySearchAssigner noveltySearchWrong(4, averageOf(), std::make_unique<FakeVectorMetric>()->hash());
    ASSERT_THROW(noveltySearchWrong.computeNeighbors(distances), std::runtime_error) << "computing neighbors should with 4 individuals and 4 neighbors";

}

TEST(NoveltySearchTest, computeNoveltyScore)
{
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());

    uint64_t id0 = 0; uint64_t id1 = 1;
    uint64_t id2 = 2; uint64_t id3 = 3;

    std::map<uint64_t, std::map<uint64_t, double>> distances;
    distances[id0] = {{id1, 0.1}, {id2, 0.3}, {id3, 1.0}};
    distances[id1] = {{id0, 0.1}, {id2, 0.2}, {id3, 0.9}};
    distances[id2] = {{id0, 0.3}, {id1, 0.2}, {id3, 0.7}};
    distances[id3] = {{id0, 1.0}, {id1, 0.9}, {id2, 0.7}};

    std::map<uint64_t, std::vector<uint64_t>> neighbors;
    neighbors[id0] = {id1, id2};
    neighbors[id1] = {id0, id2};
    neighbors[id2] = {id1, id0};
    neighbors[id3] = {id2, id1};
    
    ASSERT_NO_THROW(noveltySearch.computeNoveltyScores(distances, neighbors)) << "computing noveltyScores failed";
    std::map<uint64_t, double> noveltyScore = noveltySearch.computeNoveltyScores(distances, neighbors);

    ASSERT_EQ(noveltyScore.size(), 4);
    
    ASSERT_NE(noveltyScore.find(id0), noveltyScore.end());
    ASSERT_NE(noveltyScore.find(id1), noveltyScore.end());
    ASSERT_NE(noveltyScore.find(id2), noveltyScore.end());
    ASSERT_NE(noveltyScore.find(id3), noveltyScore.end());

    ASSERT_NEAR(noveltyScore.at(id0), (0.1 + 0.3) / 2, 0.00001);
    ASSERT_NEAR(noveltyScore.at(id1), (0.1 + 0.2) / 2, 0.00001);
    ASSERT_NEAR(noveltyScore.at(id2), (0.2 + 0.3) / 2, 0.00001);
    ASSERT_NEAR(noveltyScore.at(id3), (0.9 + 0.7) / 2, 0.00001);

    // Checking errors
    neighbors[id0].clear();
    ASSERT_THROW(noveltySearch.computeNoveltyScores(distances, neighbors), std::runtime_error) << "Should fail with an empty list of neighbors";
}



TEST(NoveltySearchTest, doSelection)
{
    CounterReset::counterReset();
    FitnessAssignment::NoveltySearchAssigner noveltySearch(2, averageOf(), std::make_unique<FakeVectorMetric>()->hash());

    auto rep = std::make_shared<Representations::FakeRepresentation>();

    std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
    Evaluation::ReinforcementProblem problem(le);

    std::vector<std::vector<double>> descriptorValues{{0.0}, {0.1}, {0.3}, {1.0}};
    std::vector<std::shared_ptr<const Individual>> indivs;
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> mapResults;

    for(const std::vector<double>& value: descriptorValues) {
        std::shared_ptr<const Individual> indiv = std::make_shared<Individual>(rep);
        indivs.push_back(indiv);

        auto mapTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        mapTemplate->addRequiredMetric(std::make_unique<FakeVectorMetric>(value));
        std::unique_ptr<Metrics::MetricMap> map = std::make_unique<Metrics::MetricMap>(mapTemplate);
        map->extractionEnd(0, *indiv, problem);

        mapResults.insert(std::make_pair(indiv->getIndividualID(), std::move(map)));
    }

    ASSERT_NO_THROW(noveltySearch.assignFitness(mapResults)) << "Assigning fitness failed";
    std::map<uint64_t, double> noveltyFitness = noveltySearch.assignFitness(mapResults);

    ASSERT_EQ(noveltyFitness.size(), 4);
    
    ASSERT_NE(noveltyFitness.find(indivs.at(0)->getIndividualID()), noveltyFitness.end());
    ASSERT_NE(noveltyFitness.find(indivs.at(1)->getIndividualID()), noveltyFitness.end());
    ASSERT_NE(noveltyFitness.find(indivs.at(2)->getIndividualID()), noveltyFitness.end());
    ASSERT_NE(noveltyFitness.find(indivs.at(3)->getIndividualID()), noveltyFitness.end());

    ASSERT_NEAR(noveltyFitness.at(indivs.at(0)->getIndividualID()), (0.1 + 0.3) / 2, 0.00001);
    ASSERT_NEAR(noveltyFitness.at(indivs.at(1)->getIndividualID()), (0.1 + 0.2) / 2, 0.00001);
    ASSERT_NEAR(noveltyFitness.at(indivs.at(2)->getIndividualID()), (0.2 + 0.3) / 2, 0.00001);
    ASSERT_NEAR(noveltyFitness.at(indivs.at(3)->getIndividualID()), (0.9 + 0.7) / 2, 0.00001);
} 

TEST(NoveltySearchTest, distanceOfInvalidDescriptorsIsInfinite)
{
    FitnessAssignment::NoveltySearchAssigner noveltySearch(1, averageOf(), FakeVectorMetric().hash());
    const std::map<uint64_t, std::map<uint64_t, double>> distances = noveltySearch.computeDistances({{0, {0.0}}, {1, {std::nan("")}}});
    EXPECT_EQ(distances.at(0).at(1), std::numeric_limits<double>::infinity());
    EXPECT_EQ(distances.at(1).at(0), std::numeric_limits<double>::infinity());
}
