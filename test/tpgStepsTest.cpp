#include <gtest/gtest.h>
#include "util/individualUtils.h"
#include <algorithm>

#include "evolution/basicEvolutionConfig.h"
#include "evolution/module.h"
#include "evolution/originTPGEvolutionConfig.h"
#include "evolution/steps/concatIndividualsStep.h"
#include "evolution/steps/mutateStep.h"
#include "evolution/steps/tpgSteps.h"
#include "evolution/steps/updateLineageStep.h"
#include "evolution/steps/updatePotentialNodesStep.h"
#include "generators/listUniformGenerator.h"
#include "generators/numericUniformGenerator.h"
#include "instructions/lambdaInstruction.h"
#include "instructions/set.h"
#include "metrics/inputMetric.h"
#include "metrics/sampledInputMetric.h"
#include "mutation/nodeTransferMutation.h"
#include "mutation/pointMutator.h"
#include "representations/LGP.h"
#include "representations/TPG.h"

#include "learn/fakeRepresentation.h"
#include "util/counterReset.h"
#include "util/lineage.h"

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
    const Evolution::BasicEvolutionConfig::Names roots;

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
    void setRoots(Evolution::EvolutionData& data, const std::vector<std::shared_ptr<Individual>>& individuals) const
    {
        data.set(this->roots.population, std::make_shared<std::vector<std::shared_ptr<Individual>>>(individuals));
    }

    // Number of vertices protected by a ProtectAggregatedStep.
    size_t nbProtected(const Evolution::EvolutionData& data) const
    {
        return data.get<std::map<uint64_t, std::shared_ptr<Individual>>>(this->protectedKey)->size();
    }

    // Initialize the data of a ProtectAggregatedStep, as the initialization of an evolution does.
    void initProtection(Evolution::ProtectAggregatedStep& step, Evolution::EvolutionData& data) const
    {
        const uint64_t generation = data.generation;
        data.generation = Evolution::EvolutionData::initGeneration;
        data.erase(protectedKey);
    data.erase(aggregatorsKey);
    step.apply(data);
        data.generation = generation;
    }

    // Individuals of the population of roots.
    std::vector<std::shared_ptr<const Individual>> rootsOf(const Evolution::EvolutionData& data) const
    {
        const std::vector<std::shared_ptr<Individual>>& individuals = *data.get<std::vector<std::shared_ptr<Individual>>>(this->roots.population);
        return {individuals.begin(), individuals.end()};
    }

    // Data where the roots have a "fitness", and empty "metrics".
    Evolution::EvolutionData makeData(const std::vector<std::shared_ptr<Individual>>& individuals) const
    {
        Evolution::EvolutionData data;
        data.generation = 1;
        this->setRoots(data, individuals);
        auto fitness = std::make_shared<std::map<uint64_t, double>>();
        for(const std::shared_ptr<const Individual>& individual: individuals) {
            (*fitness)[individual->getIndividualID()] = 1.0;
        }
        data.set(this->roots.trainingFitness, fitness);
        data.set(this->roots.trainingMetrics, std::make_shared<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>());
        return data;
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
    Evolution::EvolutionData data = makeData({leaf1, leaf2, vertexA});
    EXPECT_THROW(step.apply(data), std::runtime_error) << "The protection must be initialized first";
    initProtection(step, data);
    ASSERT_NO_THROW(step.apply(data));

    // The leaf referenced by A is not a root anymore.
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{leaf2->getIndividualID(), vertexA->getIndividualID()}));
    EXPECT_EQ(nbProtected(data), 1U);

    // Nothing changes while the aggregator is alive.
    ASSERT_NO_THROW(step.apply(data));
    EXPECT_EQ(rootsOf(data).size(), 2U);
    EXPECT_EQ(nbProtected(data), 1U);

    // The aggregator disappears: the leaf comes back, ordered by ID.
    setRoots(data, {leaf2});
    ASSERT_NO_THROW(step.apply(data));
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{leaf1->getIndividualID(), leaf2->getIndividualID()}));
    EXPECT_EQ(nbProtected(data), 0U);

    // A new evolution forgets the protected vertices.
    setRoots(data, {leaf1, vertexA});
    step.apply(data);
    EXPECT_EQ(nbProtected(data), 1U);
    data.generation = Evolution::EvolutionData::initGeneration;
    data.erase(protectedKey);
    data.erase(aggregatorsKey);
    step.apply(data);
    EXPECT_EQ(nbProtected(data), 0U);

    // The protected vertices are data of the evolution, the step keeps nothing: another step object continues the evolution.
    data.generation = 1;
    setRoots(data, {leaf1, vertexA});
    step.apply(data);
    Evolution::ProtectAggregatedStep otherStep{roots.population, protectedKey, aggregatorsKey};
    EXPECT_EQ(nbProtected(data), 1U);
    setRoots(data, {leaf2});
    otherStep.apply(data);
    EXPECT_EQ(nbProtected(data), 0U) << "The leaf comes back when its aggregator disappears";
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{leaf1->getIndividualID(), leaf2->getIndividualID()}));
}

TEST_F(TPGStepsTest, protectAggregatedChains)
{
    std::shared_ptr<Individual> leaf = makeLeaf(rep, member);
    std::shared_ptr<Individual> vertexA = makeVertex(rep, member, {leaf});
    std::shared_ptr<Individual> vertexB = makeVertex(rep, member, {vertexA});

    Evolution::ProtectAggregatedStep step{roots.population, protectedKey, aggregatorsKey};
    Evolution::EvolutionData data = makeData({leaf, vertexA, vertexB});
    initProtection(step, data);
    step.apply(data);

    // Only the top of the chain is a root, but the whole chain stays protected while it lives.
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{vertexB->getIndividualID()}));
    EXPECT_EQ(nbProtected(data), 2U);
    step.apply(data);
    EXPECT_EQ(nbProtected(data), 2U);
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{vertexB->getIndividualID()}));

    // When the top dies, A comes back as a root with its own protected leaf.
    setRoots(data, {});
    step.apply(data);
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{vertexA->getIndividualID()}));
    EXPECT_EQ(nbProtected(data), 1U);
}

TEST_F(TPGStepsTest, archiveIsADataOfThePopulation)
{
    Evolution::CreateArchiveStep create(archiveKey, memberRep->getName());
    Evolution::UpdateArchiveStep update(roots.population, roots.trainingMetrics, Metrics::InputMetric::staticHash(), archiveKey, memberRep->getName(), 10, false);
    EXPECT_EQ(create.requiredData(), (std::set<std::string>{memberRep->getName()}));
    EXPECT_EQ(create.providedData(), (std::set<std::string>{archiveKey}));
    EXPECT_EQ(update.requiredData().count(archiveKey), 1U);

    Evolution::EvolutionData data;
    data.set(memberRep->getName(), std::shared_ptr<const Representations::Representation>(memberRep));
    data.generation = Evolution::EvolutionData::initGeneration;
    EXPECT_THROW(update.apply(data), std::runtime_error) << "The archive must be created first";

    ASSERT_NO_THROW(create.apply(data));
    const std::shared_ptr<Evaluation::DataSet> archive = data.get<Evaluation::DataSet>(archiveKey);
    ASSERT_NE(archive, nullptr);
    EXPECT_THROW(update.apply(data), std::runtime_error) << "The update samples the metrics of the population";
    setRoots(data, {});
    data.set(roots.trainingMetrics, std::make_shared<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>());

    // Nothing to sample from an empty population.
    ASSERT_NO_THROW(update.apply(data));
    EXPECT_EQ(archive->size(), 0U);

    // Later generations of a fixed archive only update answers, which is nothing for an empty archive.
    Evolution::UpdateArchiveStep fixed(roots.population, roots.trainingMetrics, Metrics::InputMetric::staticHash(), archiveKey, memberRep->getName(), 10, true);
    data.generation = 3;
    ASSERT_NO_THROW(fixed.apply(data));
    EXPECT_EQ(data.get<Evaluation::DataSet>(archiveKey), archive);
    EXPECT_EQ(archive->size(), 0U);

    // A new evolution creates the archive again, replacing the previous one.
    ASSERT_NO_THROW(create.apply(data));
    EXPECT_NE(data.get<Evaluation::DataSet>(archiveKey), archive);
}

TEST_F(TPGStepsTest, updateArchiveRequiresTheInputMetric)
{
    const Metrics::SampledInputMetric measured(0.5, 10);
    const std::shared_ptr<Individual> root = makeLeaf(rep, member);
    Evolution::EvolutionData data = makeData({root});
    data.set(memberRep->getName(), std::shared_ptr<const Representations::Representation>(memberRep));
    Evolution::CreateArchiveStep(archiveKey, memberRep->getName()).apply(data);

    // The root was evaluated with the measured metric, which recorded no input.
    auto metrics = std::make_shared<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>();
    (*metrics)[root->getIndividualID()] = std::make_unique<Metrics::MetricMap>(std::make_shared<Metrics::MetricMapTemplate>(measured.cloneEmptyPtr()));
    data.set(roots.trainingMetrics, metrics);

    auto makeUpdate = [this](uint64_t inputMetric) {
        return Evolution::UpdateArchiveStep(roots.population, roots.trainingMetrics, inputMetric, archiveKey, memberRep->getName(), 10, false);
    };
    EXPECT_NO_THROW(makeUpdate(measured.hash()).apply(data)) << "No input recorded is not an error";
    EXPECT_THROW(makeUpdate(Metrics::SampledInputMetric(0.5, 20).hash()).apply(data), std::runtime_error) << "Other settings";
    EXPECT_THROW(makeUpdate(Metrics::InputMetric::staticHash()).apply(data), std::runtime_error) << "Another metric";
}

TEST_F(TPGStepsTest, updatePotentialNodesStep)
{
    // The mutation only adds nodes.
    auto transfer = std::make_shared<Mutation::NodeTransferMutation>(0.0, 1.0);
    const std::string offspringKey = roots.offspring;
    const std::string generatorKey("VertexGenerator");

    Evolution::UpdatePotentialNodesStep update(roots.population, transfer->getName());
    EXPECT_EQ(update.name(), "UpdatePotentialNodes");
    EXPECT_EQ(update.requiredData(), (std::set<std::string>{roots.population, transfer->getName()}));
    EXPECT_TRUE(update.providedData().empty()) << "The mutation is updated in place";

    // The nodes of the root have the action 7, the generator only proposes the action 0.
    auto makeActionVertex = [this](size_t action) {
        return std::make_shared<Individual>(rep, GraphBased::Genotype::singleNodeGenotype(makeNode(member, Data::DataValue::scalar<size_t>(action))));
    };
    const std::shared_ptr<Individual> root = makeActionVertex(7);
    const std::shared_ptr<Individual> child = makeActionVertex(0);
    GraphBased::NodeGenerator nodes;
    nodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>({member}));
    nodes.addGenerator(Generators::NumericUniformGenerator<size_t>(0, 0));
    const std::pair<size_t, size_t> range(1, 3);

    Evolution::EvolutionData data;
    setRoots(data, {root});
    data.set(offspringKey, std::make_shared<std::vector<std::shared_ptr<Individual>>>(std::vector<std::shared_ptr<Individual>>{child}));
    data.set(generatorKey, std::make_shared<GraphBased::GenotypeGenerator>(nodes, range, range));
    data.set(transfer->getName(), std::shared_ptr<Mutation::Mutator>(transfer));

    // The standard mutation step transfers the nodes of the root once the mutation is updated, not before.
    Evolution::MutateStep mutate(offspringKey, transfer->getName(), generatorKey);
    EXPECT_THROW(mutate.apply(data), std::runtime_error);
    ASSERT_NO_THROW(update.apply(data));
    ASSERT_NO_THROW(mutate.apply(data));
    const GraphBased::NodeGroup& group = child->getGenotype().getNodeGroup(0);
    ASSERT_GT(group.getSize(), 1U);
    size_t nbTransferred = 0;
    for(size_t idx = 0; idx < group.getSize(); idx++) {
        nbTransferred += group.getNode(idx).getValue(1).getScalar<size_t>() == 7 ? 1 : 0;
    }
    EXPECT_EQ(nbTransferred, group.getSize() - 1);
    EXPECT_EQ(root->getGenotype().getNodeGroup(0).getSize(), 1U) << "The nodes of the root are copied";

    // The mutation must be a NodeTransferMutation.
    data.set(transfer->getName(), std::shared_ptr<Mutation::Mutator>(std::make_shared<Mutation::PointMutator>(0.2, 0.5, 0.5)));
    EXPECT_THROW(update.apply(data), std::runtime_error);
}

TEST_F(TPGStepsTest, protectAggregatedIgnoresSelfReferences)
{
    // A vertex referencing itself is still a root.
    std::shared_ptr<Individual> vertex = makeLeaf(rep, member);
    vertex->setGenotype(GraphBased::Genotype::singleNodeGenotype(makeNode(member, Data::DataValue::scalar<std::shared_ptr<const Individual>>(vertex))));

    Evolution::ProtectAggregatedStep step{roots.population, protectedKey, aggregatorsKey};
    Evolution::EvolutionData data = makeData({vertex});
    initProtection(step, data);
    step.apply(data);
    EXPECT_EQ(idsOf(rootsOf(data)), (std::vector<uint64_t>{vertex->getIndividualID()}));
    EXPECT_EQ(nbProtected(data), 0U);

    // The vertex keeps itself alive until its genotype is removed.
    vertex->setGenotype(std::make_unique<GraphBased::Genotype>());
}

TEST_F(TPGStepsTest, updateGeneratorStep)
{
    // Representations of the vertices (a TPG) and of the members (an LGP, whose members can be created by the member mutator).
    const std::vector<Dimensions::Requirement> inputs{Dimensions::Requirement(Data::DataType::type<double>({4}))};
    Instructions::Set set;
    set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) -> double { return a + b; }));
    const std::shared_ptr<const Representations::Representation> members = std::make_shared<Representations::LGP>(inputs, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 1, 10);
    const size_t nbActions = 3;
    const std::shared_ptr<const Representations::TPG> tpg = std::make_shared<Representations::TPG>(inputs, nbActions, 2, 10);
    const std::shared_ptr<Mutation::Mutator> mutator = std::make_shared<Mutation::PointMutator>(0.5, 0.5, 0.5);
    Evolution::EvolutionData data;
    data.set(tpg->getName(), std::shared_ptr<const Representations::Representation>(tpg));
    data.set(members->getName(), members);
    data.set(mutator->getName(), mutator);
    RNG::RNG rng;

    // The representation of the vertices must be a TPG.
    EXPECT_THROW(Evolution::UpdateGeneratorStep("Generator", members->getName(), members->getName(), mutator->getName()).apply(data), std::runtime_error);

    // Without vertices, each node has a new member and an action, and new vertices start with the minimum number of nodes.
    Evolution::UpdateGeneratorStep("Generator", tpg->getName(), members->getName(), mutator->getName()).apply(data);
    const std::shared_ptr<GraphBased::GenotypeGenerator> generator = data.get<GraphBased::GenotypeGenerator>("Generator");
    ASSERT_EQ(generator->size(), 1U);
    EXPECT_EQ(generator->getInitRangeAt(0), (std::pair<size_t, size_t>(2, 2)));
    EXPECT_EQ(generator->getMutationRangeAt(0), (std::pair<size_t, size_t>(2, 10)));
    const GraphBased::NodeGenerator& nodes = generator->getNodeGeneratorAt(0);
    ASSERT_EQ(nodes.size(), 2U);
    for(size_t idx = 0; idx < 100; idx++) {
        const std::shared_ptr<const Individual> member = nodes.getGeneratorAt(0).initialize(rng).getScalar<std::shared_ptr<const Individual>>();
        ASSERT_EQ(&member->getRepresentation(), members.get());
        ASSERT_LT(nodes.getGeneratorAt(1).initialize(rng).getScalar<size_t>(), nbActions);
    }

    // With vertices, the destination is an action or one of the vertices.
    const std::vector<std::shared_ptr<Individual>> vertices = Mutation::initIndividuals(*mutator, tpg, *generator, 2, rng);
    data.set("Vertices", std::make_shared<std::vector<std::shared_ptr<Individual>>>(vertices));
    Evolution::UpdateGeneratorStep("Generator", tpg->getName(), members->getName(), mutator->getName(), "", "Vertices", 0.5).apply(data);
    const Generators::DataValueGenerator& destinations = data.get<GraphBased::GenotypeGenerator>("Generator")->getNodeGeneratorAt(0).getGeneratorAt(1);
    bool actionSampled = false;
    bool vertexSampled = false;
    for(size_t idx = 0; idx < 100; idx++) {
        const Data::DataValue destination = destinations.initialize(rng);
        if(destination.getElementType() == typeid(size_t)) {
            ASSERT_LT(destination.getScalar<size_t>(), nbActions);
            actionSampled = true;
        } else {
            const std::shared_ptr<const Individual> vertex = destination.getScalar<std::shared_ptr<const Individual>>();
            ASSERT_TRUE(vertex == vertices[0] || vertex == vertices[1]);
            vertexSampled = true;
        }
    }
    EXPECT_TRUE(actionSampled);
    EXPECT_TRUE(vertexSampled);
}

TEST_F(TPGStepsTest, updateGeneratorStepWithMemberGenerator)
{
    const std::vector<Dimensions::Requirement> inputs{Dimensions::Requirement(Data::DataType::type<double>({4}))};
    Instructions::Set set;
    set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) -> double { return a + b; }));
    const std::shared_ptr<const Representations::Representation> members = std::make_shared<Representations::LGP>(inputs, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 1, 10);
    const std::shared_ptr<const Representations::TPG> tpg = std::make_shared<Representations::TPG>(inputs, 3, 2, 10);
    const std::shared_ptr<Mutation::Mutator> mutator = std::make_shared<Mutation::PointMutator>(0.5, 0.5, 0.5);
    Evolution::EvolutionData data;
    data.set(tpg->getName(), std::shared_ptr<const Representations::Representation>(tpg));
    data.set(members->getName(), members);
    data.set(mutator->getName(), mutator);
    data.set(archiveKey, std::make_shared<Evaluation::DataSet>(inputs, Dimensions::Requirement(Data::DataType::type<double>({1}))));

    // The members always have 4 nodes with this generator.
    const std::string memberGeneratorKey("MemberGenerator");
    const std::unique_ptr<GraphBased::GenotypeGenerator> naive = members->getGenotypeConstraint().makeGenerator();
    const std::pair<size_t, size_t> fixedRange(4, 4);
    RNG::RNG rng;
    for(const std::string& archive: {std::string(), archiveKey}) {
        Evolution::UpdateGeneratorStep update("Generator", tpg->getName(), members->getName(), mutator->getName(), archive, "", 0.005, memberGeneratorKey);
        EXPECT_EQ(update.name(), "UpdateGenerator");
        EXPECT_EQ(update.requiredData().count(memberGeneratorKey), 1U);
        data.erase(memberGeneratorKey);
        EXPECT_THROW(update.apply(data), std::runtime_error) << "The generator of the members must be in the data";
        data.set(memberGeneratorKey, std::make_shared<GraphBased::GenotypeGenerator>(naive->getNodeGeneratorAt(0), fixedRange));
        ASSERT_NO_THROW(update.apply(data));

        const Generators::DataValueGenerator& memberValues = data.get<GraphBased::GenotypeGenerator>("Generator")->getNodeGeneratorAt(0).getGeneratorAt(0);
        for(size_t idx = 0; idx < 50; idx++) {
            const Data::DataValue value = memberValues.initialize(rng);
            ASSERT_EQ(value.getScalar<std::shared_ptr<const Individual>>()->getGenotype().getNodeGroup(0).getSize(), 4U);
            const Data::DataValue mutated = memberValues.mutate(value, rng);
            ASSERT_EQ(mutated.getScalar<std::shared_ptr<const Individual>>()->getGenotype().getNodeGroup(0).getSize(), 4U);
        }
    }
}

TEST_F(TPGStepsTest, updateLineageStep)
{
    // The living individuals are the members and the roots.
    Evolution::ConcatIndividualsStep concat({"Members", roots.population}, "Living");
    Evolution::UpdateLineageStep update("Lineage", "Living", memberRep->getName());
    EXPECT_EQ(update.requiredData(), (std::set<std::string>{"Living", memberRep->getName()}));
    EXPECT_EQ(update.providedData(), (std::set<std::string>{"Lineage"}));

    // The member is used by a root, but it is not in the population of members anymore.
    const std::shared_ptr<Individual> child = std::make_shared<Individual>(memberRep);
    child->setParentIDs({member->getIndividualID()});
    Evolution::EvolutionData data = makeData({makeLeaf(rep, member)});
    data.set(memberRep->getName(), std::shared_ptr<const Representations::Representation>(memberRep));
    data.set("Members", std::make_shared<std::vector<std::shared_ptr<Individual>>>(std::vector<std::shared_ptr<Individual>>{child}));
    concat.apply(data);
    update.apply(data);
    const std::shared_ptr<Util::Lineage> lineage = data.get<Util::Lineage>("Lineage");
    EXPECT_EQ(lineage->getDistances(member->getIndividualID()).at(child->getIndividualID()), 1);

    // The child died, the member is still used. The root is not in the family tree, which is updated in place.
    data.set("Members", std::make_shared<std::vector<std::shared_ptr<Individual>>>());
    concat.apply(data);
    update.apply(data);
    EXPECT_EQ(data.get<Util::Lineage>("Lineage"), lineage);
    EXPECT_EQ(lineage->getDistances(member->getIndividualID()).size(), 1U);

    // No root uses the member anymore.
    setRoots(data, {});
    concat.apply(data);
    update.apply(data);
    EXPECT_THROW(lineage->getDistances(member->getIndividualID()), std::out_of_range);
}

TEST_F(TPGStepsTest, transferWithoutPotentialNodes)
{
    RNG::RNG rng;
    GraphBased::NodeGroup group;
    EXPECT_THROW(Mutation::NodeTransferMutation(0.1).addNode(group, 0, GraphBased::NodeGenerator(), rng), std::runtime_error);
}
