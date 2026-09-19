#include "selector/NSLCSelector.h"
#include "instructions/addPrimitiveType.h"
#include "instructions/lambdaInstruction.h"
#include "learn/fakeMultiContinuousLearningEnvironment.h"
#include <gtest/gtest.h>

#include "selector/mapElites/mapElitesDefaultDescriptors.h"
#include "util/counterReset.h"

#include <cstdlib>

class NoveltySearchLCTest : public ::testing::Test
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

    Selector::NSLCSelector* selector;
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

        
        selector = new Selector::NSLCSelector(graph, params);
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



TEST_F(NoveltySearchLCTest, computeNoveltyScore)
{
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r0 = createPairResult({0.0}, 10); // 1.0
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r1 = createPairResult({0.1}, 8); // 0.5
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r2 = createPairResult({0.3}, 5); // 0.0
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r3 = createPairResult({1.0}, 2); // 0.0
    std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> results = {r0, r1, r2, r3};

    
    std::map<const TPG::TPGVertex *, std::map<const TPG::TPGVertex *, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances = selector->computeDistances(results);
    
    std::map<const TPG::TPGVertex *, std::vector<const TPG::TPGVertex *>, UniqueLess<TPG::TPGVertex>> neighbors = selector->computeNeighbors(distances, 2);
    std::vector<std::pair<const TPG::TPGVertex*, double>> localCompetitionScores = selector->computeLCScores(results, neighbors);

    
    ASSERT_EQ(localCompetitionScores.size(), 4);
    
    EXPECT_EQ(localCompetitionScores.at(0).first, r0.second);
    EXPECT_EQ(localCompetitionScores.at(0).second, 1.0);

    EXPECT_EQ(localCompetitionScores.at(1).first, r1.second);
    EXPECT_EQ(localCompetitionScores.at(1).second, 0.5);

    EXPECT_EQ(localCompetitionScores.at(2).first, r2.second);
    EXPECT_EQ(localCompetitionScores.at(2).second, 0.0);
    
    EXPECT_EQ(localCompetitionScores.at(3).first, r3.second);
    EXPECT_EQ(localCompetitionScores.at(3).second, 0.0);
}

TEST_F(NoveltySearchLCTest, computeParetoFronts)
{
    const TPG::TPGVertex* vertex0 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex1 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex2 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex3 = &graph->addNewTeam();

    // Values from before handcrafted
    std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> multiScores = {
        {vertex0, {0.2, 1.0}},
        {vertex1, {0.15, 0.5}},
        {vertex2, {0.25, 0.0}},
        {vertex3, {0.8, 0.0}}
    };

    std::vector<std::vector<const TPG::TPGVertex *>> fronts = selector->computeParetoFronts(multiScores);
    ASSERT_EQ(fronts.size(), 2);
    ASSERT_EQ(fronts.at(0).size(), 2);
    ASSERT_EQ(fronts.at(1).size(), 2);

    EXPECT_EQ(fronts.at(0).at(0), vertex0);
    EXPECT_EQ(fronts.at(0).at(1), vertex3);
    EXPECT_EQ(fronts.at(1).at(0), vertex1);
    EXPECT_EQ(fronts.at(1).at(1), vertex2);

    
    
    const TPG::TPGVertex* vertex4 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex5 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex6 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex7 = &graph->addNewTeam();
    // More interesting values
    std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> multiScoresHard = {
        {vertex0, {0.9, 0.2}}, // Front 0
        {vertex1, {0.8, 0.4}}, // Front 0
        {vertex2, {0.7, 0.6}}, // Front 0
        {vertex3, {0.4, 0.8}}, // Front 0
        {vertex4, {0.2, 1.0}}, // Front 0
        {vertex5, {0.6, 0.2}}, // Front 1
        {vertex6, {0.1, 0.7}}, // Front 1
        {vertex7, {0.1, 0.1}}  // Front 2
    };
    std::vector<std::vector<const TPG::TPGVertex *>> frontsHard = selector->computeParetoFronts(multiScoresHard);
    ASSERT_EQ(frontsHard.size(), 3);
    ASSERT_EQ(frontsHard.at(0).size(), 5);
    ASSERT_EQ(frontsHard.at(1).size(), 2);
    ASSERT_EQ(frontsHard.at(2).size(), 1);

    EXPECT_EQ(frontsHard.at(0).at(0)->getVertexID(), vertex0->getVertexID());
    EXPECT_EQ(frontsHard.at(0).at(1)->getVertexID(), vertex1->getVertexID());
    EXPECT_EQ(frontsHard.at(0).at(2)->getVertexID(), vertex2->getVertexID());
    EXPECT_EQ(frontsHard.at(0).at(3), vertex3);
    EXPECT_EQ(frontsHard.at(0).at(4), vertex4);
    EXPECT_EQ(frontsHard.at(1).at(0), vertex5);
    EXPECT_EQ(frontsHard.at(1).at(1), vertex6);
    EXPECT_EQ(frontsHard.at(2).at(0), vertex7);
}

TEST_F(NoveltySearchLCTest, computeCrowdingDistancesScores) 
{
    const TPG::TPGVertex* vertex0 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex1 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex2 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex3 = &graph->addNewTeam();

    // Values from before handcrafted
    std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> easyMultiScores = {
        {vertex0, {0.2, 1.0}},
        {vertex1, {0.15, 0.5}},
        {vertex2, {0.25, 0.0}},
        {vertex3, {0.8, 0.0}}
    };

    std::vector<std::vector<const TPG::TPGVertex *>> easyFronts = selector->computeParetoFronts(easyMultiScores);
    
    std::vector<const TPG::TPGVertex *> easyRanks = selector->computeCrowdingDistancesScores(easyFronts, easyMultiScores);
    ASSERT_EQ(easyRanks.size(), 4);
    EXPECT_EQ(easyRanks.at(0)->getVertexID(), vertex0->getVertexID());
    EXPECT_EQ(easyRanks.at(1)->getVertexID(), vertex3->getVertexID());
    EXPECT_EQ(easyRanks.at(2)->getVertexID(), vertex1->getVertexID());
    EXPECT_EQ(easyRanks.at(3)->getVertexID(), vertex2->getVertexID());

    
    const TPG::TPGVertex* vertex4 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex5 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex6 = &graph->addNewTeam();
    const TPG::TPGVertex* vertex7 = &graph->addNewTeam();


    // More interesting values
    std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> multiScores = {
        {vertex0, {0.9, 0.2}}, // Front 0
        {vertex1, {0.8, 0.4}}, // Front 0
        {vertex2, {0.7, 0.6}}, // Front 0
        {vertex3, {0.4, 0.8}}, // Front 0
        {vertex4, {0.2, 1.0}}, // Front 0
        {vertex5, {0.6, 0.2}}, // Front 1
        {vertex6, {0.1, 0.6}}, // Front 1
        {vertex7, {0.1, 0.1}}  // Front 2
    };
    std::vector<std::vector<const TPG::TPGVertex *>> fronts = selector->computeParetoFronts(multiScores);
    std::vector<const TPG::TPGVertex *> ranks = selector->computeCrowdingDistancesScores(fronts, multiScores);
    ASSERT_EQ(ranks.size(), 8);
    EXPECT_EQ(ranks.at(0)->getVertexID(), vertex0->getVertexID());
    EXPECT_EQ(ranks.at(1)->getVertexID(), vertex4->getVertexID());
    EXPECT_EQ(ranks.at(2)->getVertexID(), vertex3->getVertexID());
    EXPECT_EQ(ranks.at(3)->getVertexID(), vertex2->getVertexID());
    EXPECT_EQ(ranks.at(4)->getVertexID(), vertex1->getVertexID());
    EXPECT_EQ(ranks.at(5)->getVertexID(), vertex5->getVertexID());
    EXPECT_EQ(ranks.at(6)->getVertexID(), vertex6->getVertexID());
    EXPECT_EQ(ranks.at(7)->getVertexID(), vertex7->getVertexID());


}

TEST_F(NoveltySearchLCTest, doSelectionByHand)
{
    size_t nbNeig = 5;
    selector->setNbNeighbors(nbNeig);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r0 = createPairResult({-30.0, 20.2}, 1);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r1 = createPairResult({0.9, 0.8}, 2);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r2 = createPairResult({1.7, 1.2}, 3);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r3 = createPairResult({3.7, 1.4}, 4);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r4 = createPairResult({3.4, 0.2}, 5);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r5 = createPairResult({2.4, -1.2}, 6);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r6 = createPairResult({3.6, 1.1}, 7);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r7 = createPairResult({3.7, 1.4}, 8);
    std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> results = {r0, r1, r2, r3, r4, r5, r6, r7};

    auto distances = selector->computeDistances(results);
    auto neighbors = selector->computeNeighbors(distances, nbNeig);
    auto ns = selector->computeNoveltyScores(distances, neighbors);
    
    auto lcs = selector->computeLCScores(results, neighbors);

    std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> scores;
    for(size_t idx = 0; idx < ns.size(); idx++) {
        scores[ns.at(idx).first][0] = ns.at(idx).second;
        scores[lcs.at(idx).first][1] = lcs.at(idx).second;
    }
    auto fronts = selector->computeParetoFronts(scores);
    auto crowding = selector->computeCrowdingDistancesScores(fronts, scores);

    selector->truncationSelection(results, crowding);
    ASSERT_EQ(results.size(), 4);
    auto it = results.begin();
    ASSERT_EQ(it->second->getVertexID(), r0.second->getVertexID());
    it ++;
    ASSERT_EQ(it->second->getVertexID(), r1.second->getVertexID());
    it ++;
    ASSERT_EQ(it->second->getVertexID(), r5.second->getVertexID());
    it ++;
    ASSERT_EQ(it->second->getVertexID(), r7.second->getVertexID());
}

TEST_F(NoveltySearchLCTest, doSelection)
{
    size_t nbNeig = 5;
    selector->setNbNeighbors(nbNeig);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r0 = createPairResult({-30.0, 20.2}, 1);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r1 = createPairResult({0.9, 0.8}, 2);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r2 = createPairResult({1.7, 1.2}, 3);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r3 = createPairResult({3.7, 1.4}, 4);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r4 = createPairResult({3.4, 0.2}, 5);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r5 = createPairResult({2.4, -1.2}, 6);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r6 = createPairResult({3.6, 1.1}, 7);
    std::pair<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex *> r7 = createPairResult({3.7, 1.4}, 8);
    std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*> results = {r0, r1, r2, r3, r4, r5, r6, r7};

    selector->doSelection(results, rng);
    ASSERT_EQ(results.size(), 4);
    auto it = results.begin();
    ASSERT_EQ(it->second->getVertexID(), r0.second->getVertexID());
    it ++;
    ASSERT_EQ(it->second->getVertexID(), r1.second->getVertexID());
    it ++;
    ASSERT_EQ(it->second->getVertexID(), r5.second->getVertexID());
    it ++;
    ASSERT_EQ(it->second->getVertexID(), r7.second->getVertexID());



    selector->setNbNeighbors(0);
    ASSERT_THROW(selector->doSelection(results, rng), std::runtime_error);
    selector->setDescriptor(nullptr);
    ASSERT_THROW(selector->doSelection(results, rng), std::runtime_error);
}


