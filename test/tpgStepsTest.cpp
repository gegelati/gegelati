#include <gtest/gtest.h>
#include "util/individualUtils.h"
#include <algorithm>

#include "evolution/basicEvolutionConfig.h"
#include "learn/populationNames.h"
#include "evolution/module.h"
#include "evolution/originTPGEvolutionConfig.h"
#include "evolution/steps/tpgSteps.h"
#include "metrics/inputMetric.h"
#include "mutation/pointMutator.h"

#include "learn/fakeRepresentation.h"
#include "util/counterReset.h"

namespace {
    // Node bidding with the member for a destination which is either an action or a vertex.
    std::unique_ptr<GraphBased::GPNode> makeNode(const std::shared_ptr<const Individual>& member, Data::DataValue destination)
    {
        std::vector<Data::DataValue> values;
        values.push_back(Data::DataValue::scalar<std::shared_ptr<const Individual>>(member));
        values.push_back(std::move(destination));
        return std::make_unique<GraphBased::GPNode>(values);
    }

    std::shared_ptr<Individual> makeVertex(std::shared_ptr<const Representations::Representation> rep, const std::shared_ptr<const Individual>& member,
                                           const std::vector<std::shared_ptr<const Individual>>& destinations)
    {
        auto group = std::make_unique<GraphBased::NodeGroup>();
        for(const std::shared_ptr<const Individual>& destination: destinations) {
            group->addNode(makeNode(member, Data::DataValue::scalar<std::shared_ptr<const Individual>>(destination)));
        }
        return std::make_shared<Individual>(rep, GraphBased::Genotype::singleGroupGenotype(std::move(group)));
    }

    std::shared_ptr<Individual> makeLeaf(std::shared_ptr<const Representations::Representation> rep, const std::shared_ptr<const Individual>& member)
    {
        auto group = std::make_unique<GraphBased::NodeGroup>();
        group->addNode(makeNode(member, Data::DataValue::scalar<size_t>(0)));
        return std::make_shared<Individual>(rep, GraphBased::Genotype::singleGroupGenotype(std::move(group)));
    }

    std::vector<uint64_t> idsOf(const std::vector<std::shared_ptr<const Individual>>& individuals)
    {
        std::vector<uint64_t> ids;
        for(const std::shared_ptr<const Individual>& individual: individuals) {
            ids.push_back(individual->getIndividualID());
        }
        return ids;
    }
}

class TPGStepsTest : public ::testing::Test
{
  protected:
    std::shared_ptr<Representations::FakeRepresentation> rep = std::make_shared<Representations::FakeRepresentation>();
    // Representation of the members, another one than the one of the vertices (see Evolution::getMembersOf).
    std::shared_ptr<Representations::FakeRepresentation> memberRep = std::make_shared<Representations::FakeRepresentation>();
    std::shared_ptr<const Individual> member;
    // Keys of the population of roots.
    const Evolution::BasicEvolutionConfig::Names roots{namesOf("Roots")};

    // Keys of data of the steps.
    const std::string archiveKey{"archive"};
    const std::string protectedKey{"protectedVertices"};
    const std::string aggregatorsKey{"aggregators"};

    virtual void SetUp()
    {
        CounterReset::counterReset();
        member = std::make_shared<Individual>(memberRep);
    }

    // Replace the individuals of the population of roots.
    void setRoots(Evolution::EvolutionData& state, const std::vector<std::shared_ptr<Individual>>& individuals) const
    {
        state.set(this->roots.population, std::make_shared<std::vector<std::shared_ptr<Individual>>>(individuals));
    }

    // Number of vertices protected by a ProtectAggregatedStep.
    size_t nbProtected(const Evolution::EvolutionData& state) const
    {
        return state.get<std::map<uint64_t, std::shared_ptr<Individual>>>(this->protectedKey)->size();
    }

    // Initialize the data of a ProtectAggregatedStep, as the initialization of an evolution does.
    void initProtection(Evolution::ProtectAggregatedStep& step, Evolution::EvolutionData& state) const
    {
        const uint64_t generation = state.generation;
        state.generation = Evolution::EvolutionData::initGeneration;
        state.erase(protectedKey);
    state.erase(aggregatorsKey);
    step.apply(state);
        state.generation = generation;
    }

    // Individuals of the population of roots.
    std::vector<std::shared_ptr<const Individual>> rootsOf(const Evolution::EvolutionData& state) const
    {
        const std::vector<std::shared_ptr<Individual>>& individuals = *state.get<std::vector<std::shared_ptr<Individual>>>(this->roots.population);
        return {individuals.begin(), individuals.end()};
    }

    // State where the roots have a "fitness", and empty "metrics".
    Evolution::EvolutionData makeState(const std::vector<std::shared_ptr<Individual>>& individuals) const
    {
        Evolution::EvolutionData state;
        state.generation = 1;
        this->setRoots(state, individuals);
        auto fitness = std::make_shared<std::map<uint64_t, double>>();
        for(const std::shared_ptr<const Individual>& individual: individuals) {
            (*fitness)[individual->getIndividualID()] = 1.0;
        }
        state.set(this->roots.trainingFitness, fitness);
        state.set(this->roots.trainingMetrics, std::make_shared<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>());
        return state;
    }
};

TEST_F(TPGStepsTest, graphHelpers)
{
    std::shared_ptr<Individual> leaf1 = makeLeaf(rep, member);
    std::shared_ptr<Individual> leaf2 = makeLeaf(rep, member);
    std::shared_ptr<Individual> vertexA = makeVertex(rep, member, {leaf2, leaf1, leaf2});
    std::shared_ptr<Individual> vertexB = makeVertex(rep, member, {vertexA});

    // Direct references, without duplicates and ordered by ID.
    EXPECT_EQ(idsOf(Evolution::getSubVertices(*vertexA)), (std::vector<uint64_t>{leaf1->getIndividualID(), leaf2->getIndividualID()}));
    EXPECT_TRUE(Evolution::getSubVertices(*leaf1).empty());

    // Everything reachable, roots included.
    std::vector<std::shared_ptr<const Individual>> all = Evolution::getAllVertices({vertexB});
    EXPECT_EQ(idsOf(all), (std::vector<uint64_t>{leaf1->getIndividualID(), leaf2->getIndividualID(), vertexA->getIndividualID(), vertexB->getIndividualID()}));
    EXPECT_EQ(Evolution::getAllVertices({vertexB, vertexA, leaf1}).size(), 4U);

    // Members are the ones used by the nodes.
    std::vector<std::shared_ptr<const Individual>> members = Evolution::getMembersOf(all, *memberRep);
    ASSERT_EQ(members.size(), 1U);
    EXPECT_EQ(members.at(0), member);
}

TEST_F(TPGStepsTest, protectAggregated)
{
    std::shared_ptr<Individual> leaf1 = makeLeaf(rep, member);
    std::shared_ptr<Individual> leaf2 = makeLeaf(rep, member);
    std::shared_ptr<Individual> vertexA = makeVertex(rep, member, {leaf1});

    Evolution::ProtectAggregatedStep step{roots.population, protectedKey, aggregatorsKey};
    EXPECT_EQ(step.providedData(), (std::set<std::string>{roots.population, protectedKey, aggregatorsKey}));
    Evolution::EvolutionData state = makeState({leaf1, leaf2, vertexA});
    EXPECT_THROW(step.apply(state), std::runtime_error) << "The protection must be initialized first";
    initProtection(step, state);
    ASSERT_NO_THROW(step.apply(state));

    // The leaf referenced by A is not a root anymore.
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{leaf2->getIndividualID(), vertexA->getIndividualID()}));
    EXPECT_EQ(nbProtected(state), 1U);

    // Nothing changes while the aggregator is alive.
    ASSERT_NO_THROW(step.apply(state));
    EXPECT_EQ(rootsOf(state).size(), 2U);
    EXPECT_EQ(nbProtected(state), 1U);

    // The aggregator disappears: the leaf comes back, ordered by ID.
    setRoots(state, {leaf2});
    ASSERT_NO_THROW(step.apply(state));
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{leaf1->getIndividualID(), leaf2->getIndividualID()}));
    EXPECT_EQ(nbProtected(state), 0U);

    // A new evolution forgets the protected vertices.
    setRoots(state, {leaf1, vertexA});
    step.apply(state);
    EXPECT_EQ(nbProtected(state), 1U);
    state.generation = Evolution::EvolutionData::initGeneration;
    state.erase(protectedKey);
    state.erase(aggregatorsKey);
    step.apply(state);
    EXPECT_EQ(nbProtected(state), 0U);

    // The protected vertices are data of the state, the step keeps nothing: another step object continues the evolution.
    state.generation = 1;
    setRoots(state, {leaf1, vertexA});
    step.apply(state);
    Evolution::ProtectAggregatedStep otherStep{roots.population, protectedKey, aggregatorsKey};
    EXPECT_EQ(nbProtected(state), 1U);
    setRoots(state, {leaf2});
    otherStep.apply(state);
    EXPECT_EQ(nbProtected(state), 0U) << "The leaf comes back when its aggregator disappears";
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{leaf1->getIndividualID(), leaf2->getIndividualID()}));
}

TEST_F(TPGStepsTest, protectAggregatedChains)
{
    std::shared_ptr<Individual> leaf = makeLeaf(rep, member);
    std::shared_ptr<Individual> vertexA = makeVertex(rep, member, {leaf});
    std::shared_ptr<Individual> vertexB = makeVertex(rep, member, {vertexA});

    Evolution::ProtectAggregatedStep step{roots.population, protectedKey, aggregatorsKey};
    Evolution::EvolutionData state = makeState({leaf, vertexA, vertexB});
    initProtection(step, state);
    step.apply(state);

    // Only the top of the chain is a root, but the whole chain stays protected while it lives.
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{vertexB->getIndividualID()}));
    EXPECT_EQ(nbProtected(state), 2U);
    step.apply(state);
    EXPECT_EQ(nbProtected(state), 2U);
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{vertexB->getIndividualID()}));

    // When the top dies, A comes back as a root with its own protected leaf.
    setRoots(state, {});
    step.apply(state);
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{vertexA->getIndividualID()}));
    EXPECT_EQ(nbProtected(state), 1U);
}

TEST_F(TPGStepsTest, archiveIsADataOfThePopulation)
{
    Evolution::CreateArchiveStep create(archiveKey, {Dimensions::Requirement(Data::DataType::type<int>({2}))});
    Evolution::UpdateArchiveStep update(roots.population, roots.trainingMetrics, archiveKey, memberRep->getName(), 10, false);
    EXPECT_EQ(create.providedData(), (std::set<std::string>{archiveKey}));
    EXPECT_EQ(update.requiredData().count(archiveKey), 1U);

    Evolution::EvolutionData state;
    state.set(memberRep->getName(), std::shared_ptr<const Representations::Representation>(memberRep));
    state.generation = Evolution::EvolutionData::initGeneration;
    EXPECT_THROW(update.apply(state), std::runtime_error) << "The archive must be created first";

    ASSERT_NO_THROW(create.apply(state));
    const std::shared_ptr<Evaluation::DataSet> archive = state.get<Evaluation::DataSet>(archiveKey);
    ASSERT_NE(archive, nullptr);
    EXPECT_THROW(update.apply(state), std::runtime_error) << "The update samples the metrics of the population";
    setRoots(state, {});
    state.set(roots.trainingMetrics, std::make_shared<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>());

    // Nothing to sample from an empty population.
    ASSERT_NO_THROW(update.apply(state));
    EXPECT_EQ(archive->size(), 0U);

    // Later generations of a fixed archive only update answers, which is nothing for an empty archive.
    Evolution::UpdateArchiveStep fixed(roots.population, roots.trainingMetrics, archiveKey, memberRep->getName(), 10, true);
    state.generation = 3;
    ASSERT_NO_THROW(fixed.apply(state));
    EXPECT_EQ(state.get<Evaluation::DataSet>(archiveKey), archive);
    EXPECT_EQ(archive->size(), 0U);

    // A new evolution creates the archive again, replacing the previous one.
    ASSERT_NO_THROW(create.apply(state));
    EXPECT_NE(state.get<Evaluation::DataSet>(archiveKey), archive);
}

TEST_F(TPGStepsTest, mutateVerticesStep)
{
    auto transfer = std::make_shared<Mutation::NodeTransferMutation>(0.1, 0.7, 0.7);
    const Evolution::BasicEvolutionConfig::Names vertices(namesOf("Vertices"));
    const auto offspring = vertices.offspring;
    const std::string generatorKey("VertexGenerator");

    // Mutated vertices transfer the nodes of the roots, with the generator and the mutation found in the data.
    Evolution::MutateVerticesStep mutate(offspring, vertices.population, generatorKey, transfer->getName(), 2);
    EXPECT_EQ(mutate.name(), "MutateVertices");
    EXPECT_EQ(mutate.requiredData(), (std::set<std::string>{offspring, vertices.population, generatorKey, transfer->getName()}));
    EXPECT_TRUE(mutate.providedData().empty()) << "Vertices are mutated in place";

    // The mutation must be a NodeTransferMutation.
    Evolution::EvolutionData state;
    state.set(transfer->getName(), std::shared_ptr<Mutation::Mutator>(std::make_shared<Mutation::PointMutator>(0.2, 0.5, 0.5)));
    EXPECT_THROW(mutate.apply(state), std::runtime_error);
}

TEST_F(TPGStepsTest, protectAggregatedIgnoresSelfReferences)
{
    // A vertex referencing itself is still a root.
    std::shared_ptr<Individual> vertex = makeLeaf(rep, member);
    vertex->setGenotype(GraphBased::Genotype::singleNodeGenotype(makeNode(member, Data::DataValue::scalar<std::shared_ptr<const Individual>>(vertex))));

    Evolution::ProtectAggregatedStep step{roots.population, protectedKey, aggregatorsKey};
    Evolution::EvolutionData state = makeState({vertex});
    initProtection(step, state);
    step.apply(state);
    EXPECT_EQ(idsOf(rootsOf(state)), (std::vector<uint64_t>{vertex->getIndividualID()}));
    EXPECT_EQ(nbProtected(state), 0U);

    // The vertex keeps itself alive until its genotype is removed.
    vertex->setGenotype(std::make_unique<GraphBased::Genotype>());
}

TEST_F(TPGStepsTest, updateGeneratorRequiresATPG)
{
    Evolution::EvolutionData state;
    state.set(rep->getName(), std::shared_ptr<const Representations::Representation>(rep));
    Evolution::UpdateGeneratorStep update("Generator", rep->getName(), rep->getName(), "MemberMutator");
    EXPECT_THROW(update.apply(state), std::runtime_error);
}

TEST_F(TPGStepsTest, transferWithoutPotentialNodes)
{
    RNG::RNG rng;
    GraphBased::NodeGroup group;
    EXPECT_THROW(Mutation::NodeTransferMutation(0.1).addNode(group, 0, GraphBased::NodeGenerator(), rng), std::runtime_error);
}
