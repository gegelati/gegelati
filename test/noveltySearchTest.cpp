#include "selector/noveltySearch.h"
#include "instructions/addPrimitiveType.h"
#include "instructions/lambdaInstruction.h"
#include "learn/fakeMultiContinuousLearningEnvironment.h"
#include <gtest/gtest.h>

#include "selector/mapElites/mapElitesDefaultDescriptors.h"
#include "util/counterReset.h"

#include <cstdlib>

class NoveltySearchTest : public ::testing::Test
{
  protected:
    const size_t size1{24};
    const size_t size2{32};
    Mutator::RNG rng{42};
    Learn::LearningParameters params;
    std::shared_ptr<TPG::TPGGraph> graph;
    Environment* e = NULL;
    Instructions::Set set;
    std::vector<std::reference_wrapper<const Data::DataHandler>> vect;

    Selector::NoveltySearch* selector;
    std::shared_ptr<Selector::MapElites::DefaultDescriptors::ActionValues>
        descriptor;

    FakeMultiContinuousLearningEnvironment* dummyEnv;

    void SetUp() override
    {
        CounterReset::counterReset();
        vect.push_back(
            *(new Data::PrimitiveTypeArray<double>((unsigned int)size1)));
        vect.push_back(
            *(new Data::PrimitiveTypeArray<float>((unsigned int)size2)));

        set.add(*(new Instructions::AddPrimitiveType<float>()));
        auto minus = [](double a, double b) -> double { return a - b; };
        set.add(*(new Instructions::LambdaInstruction<double, double>(minus)));

        params.nbRegisters = 8;
        params.nbProgramConstant = 1;
        params.selection.truncation.ratioDeletedRoots = 0.5;
        e = new Environment(set, params, vect, 3);
        graph = std::make_shared<TPG::TPGGraph>(*e);
        descriptor = std::make_shared<Selector::MapElites::DefaultDescriptors::ActionValues>();
        // Minimal init for descriptor
        dummyEnv = new FakeMultiContinuousLearningEnvironment(1);
        descriptor->initDescriptor(*graph, *dummyEnv);

        
        selector = new Selector::NoveltySearch(graph, params);
        selector->setNbNeighbors(2);
        selector->setDescriptor(descriptor);


    }

    void TearDown() override
    {
        delete selector;
    }

  public:
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> createPairResult(std::vector<double> descriptorValues, double score) {
        const TPG::TPGVertex* root = &graph->addNewTeam();
        
        std::map<std::shared_ptr<const Selector::MapElites::MapElitesDescriptor>, std::vector<double>> mapDescriptors;
        mapDescriptors.insert(std::make_pair(descriptor, descriptorValues));
        
        auto metrics = std::make_shared<Selector::MapElites::MapElitesSelectionMetrics>(score, mapDescriptors);
        auto eval = std::make_shared<Learn::EvaluationResult>(metrics, 1u);
        return std::make_pair(eval, root);
    }
};


TEST_F(NoveltySearchTest, CreateSelectionMetrics)
{
    EXPECT_NO_THROW(selector->createSelectionMetrics());


    auto metrics = selector->createSelectionMetrics();
    ASSERT_NE(metrics, nullptr);

    auto casted = std::dynamic_pointer_cast<
        Selector::MapElites::MapElitesSelectionMetrics>(metrics);
    ASSERT_NE(casted, nullptr);

    std::shared_ptr<const Selector::MapElites::MapElitesDescriptor> d = nullptr;
    selector->setDescriptor(d);
    EXPECT_THROW(selector->createSelectionMetrics(), std::runtime_error);

    auto d2 = std::make_shared<Selector::MapElites::DefaultDescriptors::ActionValues>(); // NOT initialized
    selector->setDescriptor(d);
    EXPECT_THROW(selector->createSelectionMetrics(), std::runtime_error);
}

TEST_F(NoveltySearchTest, computeDistances) 
{
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r0 = createPairResult({0.0}, 10);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r1 = createPairResult({0.1}, 8);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r2 = createPairResult({0.3}, 5);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r3 = createPairResult({1.0}, 2);
    std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> results = {r0, r1, r2, r3};

    std::map<const TPG::TPGVertex *, std::map<const TPG::TPGVertex *, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances = selector->computeDistances(results);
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
        ASSERT_EQ(it->first->getVertexID(), idx) << "Should be good index";
        ASSERT_EQ(it->second.size(), 3) << "Should be size 2";
        
        size_t idy = 0;
        for(auto itY = it->second.begin(); itY != it->second.end(); itY++) {
            EXPECT_EQ(itY->first->getVertexID(), expectedIDs.at(idx).at(idy)) << "Should be good index";
            
            ASSERT_NEAR(itY->second, expectedDistances.at(idx).at(idy), 0.00001) << "Should be good Distance";
         
            idy++;
        }

        idx++;
    }
}

TEST_F(NoveltySearchTest, computeNeighborsTest)
{
    const TPG::TPGVertex* vertex0 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex1 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex2 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex3 = &graph->addNewTeam();

    std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances;
    distances[vertex0] = {{vertex1, 0.1}, {vertex2, 0.3}, {vertex3, 1.0}};
    distances[vertex1] = {{vertex0, 0.1}, {vertex2, 0.2}, {vertex3, 0.9}};
    distances[vertex2] = {{vertex0, 0.3}, {vertex1, 0.2}, {vertex3, 0.7}};
    distances[vertex3] = {{vertex0, 1.0}, {vertex1, 0.9}, {vertex2, 0.7}};


    std::map<const TPG::TPGVertex *, std::vector<const TPG::TPGVertex *>, UniqueLess<TPG::TPGVertex>> neighbors = selector->computeNeighbors(distances, 2);

    ASSERT_EQ(neighbors.size(), 4);

    ASSERT_EQ(neighbors.at(vertex0).size(), 2);
    ASSERT_EQ(neighbors.at(vertex0).at(0), vertex1);
    ASSERT_EQ(neighbors.at(vertex0).at(1), vertex2);

    ASSERT_EQ(neighbors.at(vertex1).size(), 2);
    ASSERT_EQ(neighbors.at(vertex1).at(0), vertex0);
    ASSERT_EQ(neighbors.at(vertex1).at(1), vertex2);

    ASSERT_EQ(neighbors.at(vertex2).size(), 2);
    ASSERT_EQ(neighbors.at(vertex2).at(0), vertex1);
    ASSERT_EQ(neighbors.at(vertex2).at(1), vertex0);

    ASSERT_EQ(neighbors.at(vertex3).size(), 2);
    ASSERT_EQ(neighbors.at(vertex3).at(0), vertex2);
    ASSERT_EQ(neighbors.at(vertex3).at(1), vertex1);
}

TEST_F(NoveltySearchTest, computeNoveltyScore)
{
    const TPG::TPGVertex* vertex0 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex1 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex2 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex3 = &graph->addNewTeam();

    std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances;

    distances[vertex0] = {{vertex1, 0.1}, {vertex2, 0.3}, {vertex3, 1.0}};
    distances[vertex1] = {{vertex0, 0.1}, {vertex2, 0.2}, {vertex3, 0.9}};
    distances[vertex2] = {{vertex0, 0.3}, {vertex1, 0.2}, {vertex3, 0.7}};
    distances[vertex3] = {{vertex0, 1.0}, {vertex1, 0.9}, {vertex2, 0.7}};


    std::map<const TPG::TPGVertex *, std::vector<const TPG::TPGVertex *>, UniqueLess<TPG::TPGVertex>> neighbors = selector->computeNeighbors(distances, 2);
    std::vector<std::pair<const TPG::TPGVertex*, double>> noveltyScore = selector->computeNoveltyScores(distances, neighbors);

    ASSERT_EQ(noveltyScore.size(), 4);
    
    ASSERT_EQ(noveltyScore.at(0).first, vertex3);
    ASSERT_EQ(noveltyScore.at(0).second, (0.9 + 0.7) / 2);

    ASSERT_EQ(noveltyScore.at(1).first, vertex2);
    ASSERT_EQ(noveltyScore.at(1).second, (0.2 + 0.3) / 2);

    ASSERT_EQ(noveltyScore.at(2).first, vertex0);
    ASSERT_EQ(noveltyScore.at(2).second, (0.1 + 0.3) / 2);
    
    ASSERT_EQ(noveltyScore.at(3).first, vertex1);
    ASSERT_EQ(noveltyScore.at(3).second, (0.1 + 0.2) / 2);
}

TEST_F(NoveltySearchTest, truncationSelection) 
{
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r0 = createPairResult({0.2}, 10);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r1 = createPairResult({0.0}, 8);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r2 = createPairResult({0.0}, 5);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r3 = createPairResult({0.0}, 2);
    ASSERT_EQ(graph->getNbVertices(), 4);
    
    std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> results = {r0, r1, r2, r3};

    std::vector<const TPG::TPGVertex*> ranks = {r3.second, r2.second, r1.second, r0.second};
    selector->truncationSelection(results, ranks);

    ASSERT_EQ(results.size(), 2) << "Should have only 2 results left";
    auto it = results.begin();

    ASSERT_EQ(it->second, r3.second) << "Should have kept the two worse individual regarding fitness";
    it++;
    ASSERT_EQ(it->second, r2.second) << "Should have kept the two worse individual regarding fitness";
    
    ASSERT_TRUE(graph->hasVertex(*r3.second));
    ASSERT_TRUE(graph->hasVertex(*r2.second));
    ASSERT_EQ(graph->getNbVertices(), 2);
}


TEST_F(NoveltySearchTest, doSelection)
{
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r0 = createPairResult({0.0}, 10);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r1 = createPairResult({0.1}, 8);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r2 = createPairResult({0.3}, 5);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r3 = createPairResult({1.0}, 2);
    std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> results = {r0, r1, r2, r3};

    selector->doSelection(results, rng);

    ASSERT_EQ(results.size(), 2) << "Should have only 2 results left";
    auto it = results.begin();

    ASSERT_EQ(it->second, r3.second) << "Should have kept the two worse individual regarding fitness";
    it++;
    ASSERT_EQ(it->second, r2.second) << "Should have kept the two worse individual regarding fitness";
    
    ASSERT_TRUE(graph->hasVertex(*r3.second));
    ASSERT_TRUE(graph->hasVertex(*r2.second));
    ASSERT_EQ(graph->getNbVertices(), 2);

    selector->setNbNeighbors(0);
    ASSERT_THROW(selector->doSelection(results, rng), std::runtime_error);
    selector->setDescriptor(nullptr);
    ASSERT_THROW(selector->doSelection(results, rng), std::runtime_error);
} 


