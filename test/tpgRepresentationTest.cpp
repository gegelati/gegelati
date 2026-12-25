/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019 - 2022)
 * Nicolas Sourbier <nsourbie@insa-rennes.fr> (2020)
 * Pierre-Yves Le Rolland-Raumer <plerolla@insa-rennes.fr> (2020)
 * Quentin Vacher <qvacher@insa-rennes.fr> (2023 - 2025)
 *
 * GEGELATI is an open-source reinforcement learning framework for training
 * artificial intelligence based on Tangled Program Graphs (TPGs).
 *
 * This software is governed by the CeCILL-C license under French law and
 * abiding by the rules of distribution of free software. You can use,
 * modify and/ or redistribute the software under the terms of the CeCILL-C
 * license as circulated by CEA, CNRS and INRIA at the following URL
 * "http://www.cecill.info".
 *
 * As a counterpart to the access to the source code and rights to copy,
 * modify and redistribute granted by the license, users are provided only
 * with a limited warranty and the software's author, the holder of the
 * economic rights, and the successive licensors have only limited
 * liability.
 *
 * In this respect, the user's attention is drawn to the risks associated
 * with loading, using, modifying and/or developing or reproducing the
 * software by the user in light of its specific status of free software,
 * that may mean that it is complicated to manipulate, and that also
 * therefore means that it is reserved for developers and experienced
 * professionals having in-depth computer knowledge. Users are therefore
 * encouraged to load and test the software's suitability as regards their
 * requirements in conditions enabling the security of their systems and/or
 * data to be ensured and, more generally, to use and operate it in the
 * same conditions as regards security.
 *
 * The fact that you are presently reading this means that you have had
 * knowledge of the CeCILL-C license and that you accept its terms.
 */

#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include <numeric>
#include <cmath>

#include "representations/TPG.h"
#include "generators/listUniformGenerator.h"
#include "generators/multiGenerator.h"
#include "generators/numericUniformGenerator.h"
#include "graphBased/genotypeGenerator.h"
#include "mutation/pointMutator.h"
#include "representations/LGP.h"
#include "constraints/numericRange.h"
#include "constraints/individualConstraint.h"
#include "constraints/multiConstraint.h"

#include "individual.h"

#include "instructions/lambdaInstruction.h"
#include "util/counterReset.h"

class TPGRepresentationTest : public ::testing::Test
{
  protected:
    Instructions::Set set;

    std::shared_ptr<Representations::Representation> memberRepresentation;

    Dimensions::Requirement inputType;

    virtual void SetUp()
    {   
        CounterReset::counterReset();
        auto add = [](double a, double b) -> double { return a + b; };
        auto minus = [](double a, double b) -> double { return a - b; };
        auto times = [](double a, double b) -> double { return a * b; };
        auto div = [](double a, double b) -> double { return a / b; };
        
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(add));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(minus));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(times));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(div));

        inputType = Dimensions::Requirement(Data::DataType::type<double>({4}));

        memberRepresentation = std::make_shared<Representations::LGP>(std::vector<Dimensions::Requirement>{inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 1, 10);
    }

    virtual void TearDown()
    {
        memberRepresentation = nullptr;
    }
};

TEST_F(TPGRepresentationTest, Constructor)
{
    Representations::TPG* representation;
    Representations::TPG* representation2;

    ASSERT_NO_THROW(representation = new Representations::TPG({inputType}, 3, 2)) << "Constructor of Representation failed.";

    ASSERT_NO_THROW(representation->cloneUniquePtr()) << "Cloning should not fail";
    ASSERT_EQ(representation->getDetails(), "TPG(3 actions, 2 to 2 members)");

    ASSERT_NO_THROW(delete representation) << "Destructor of Representation failed.";
}

TEST_F(TPGRepresentationTest, Cloning)
{
    Representations::TPG representation({inputType}, 3, 2, 10);

    std::unique_ptr<Representations::Representation> clone1;
    ASSERT_NO_THROW(clone1 = std::move(representation.cloneUniquePtr())) << "Cloning should not fail";
}


TEST_F(TPGRepresentationTest, getGenotypeConstraint)
{
    size_t nbActions = 3;
    Representations::TPG representation({inputType}, nbActions, 2, 10);
    const GraphBased::GenotypeConstraint& constraint = representation.getGenotypeConstraint();

    ASSERT_EQ(constraint.size(), 1) << "Size of constraint should be 1";
    ASSERT_EQ(constraint.getRangeAt(0).first, 2) << "Low range should be 2";
    ASSERT_EQ(constraint.getRangeAt(0).second, 10) << "Low range should be 10";

    const GraphBased::NodeConstraint& nodeConstraint = constraint.getNodeConstraintAt(0);
    ASSERT_EQ(nodeConstraint.size(), 2) << "Size should be 2";

    // A member returns a bid, a destination is an action or another TPG.
    const Constraints::NumericRange<size_t> actions = Constraints::NumericRange<size_t>::between(0, nbActions - 1);
    EXPECT_TRUE(nodeConstraint.getConstraintAt(0) == Constraints::IndividualConstraint({inputType}, Constraints::NumericRange<double>::unbounded()));
    EXPECT_TRUE(nodeConstraint.getConstraintAt(1) == Constraints::MultiConstraint({actions.cloneSharedPtr(), Constraints::IndividualConstraint({inputType}, actions).cloneSharedPtr()}));
}


TEST_F(TPGRepresentationTest, noNaiveGenotypeGenerator)
{
    // The members are individuals, which cannot be made from the constraint: a generator must be given (see generatedGenotypesAreValid).
    auto representation = std::make_shared<Representations::TPG>(std::vector<Dimensions::Requirement>{inputType}, 3, 2, 10);
    EXPECT_THROW(representation->getGenotypeConstraint().makeGenerator(), std::runtime_error);
}

TEST_F(TPGRepresentationTest, generatedGenotypesAreValid)
{
    // The constraint of a TPG has no naive generator: the generator of its genotypes is made of a generator of members and one of destinations.
    RNG::RNG rng;
    const size_t nbActions = 3;
    auto representation = std::make_shared<Representations::TPG>(std::vector<Dimensions::Requirement>{inputType}, nbActions, 2, 10);
    const std::pair<size_t, size_t> range = representation->getGenotypeConstraint().getRangeAt(0);
    Mutation::PointMutator mutator(0.5, 0.5, 0.5);
    const std::vector<std::shared_ptr<Individual>> createdMembers = Mutation::initIndividuals(mutator, memberRepresentation, *memberRepresentation->getGenotypeConstraint().makeGenerator(), 3, rng);
    const std::vector<std::shared_ptr<const Individual>> members(createdMembers.begin(), createdMembers.end());

    // Vertices bidding with the members for actions.
    GraphBased::NodeGenerator actionNodes;
    actionNodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(members));
    actionNodes.addGenerator(Generators::NumericUniformGenerator<size_t>(0, nbActions - 1));
    const std::vector<std::shared_ptr<Individual>> createdVertices = Mutation::initIndividuals(mutator, representation, GraphBased::GenotypeGenerator(actionNodes, range), 5, rng);
    const std::vector<std::shared_ptr<const Individual>> vertices(createdVertices.begin(), createdVertices.end());

    // Vertices bidding with the members for actions or for the first vertices.
    GraphBased::NodeGenerator tangledNodes;
    tangledNodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(members));
    Generators::MultiGenerator destination;
    destination.addGenerator(Generators::NumericUniformGenerator<size_t>(0, nbActions - 1));
    destination.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(vertices));
    tangledNodes.addGenerator(destination);
    const std::vector<std::shared_ptr<Individual>> tangled = Mutation::initIndividuals(mutator, representation, GraphBased::GenotypeGenerator(tangledNodes, range), 5, rng);

    for(const std::shared_ptr<const Individual>& vertex: vertices) {
        EXPECT_TRUE(vertex->isValid());
    }
    for(const std::shared_ptr<const Individual>& vertex: tangled) {
        EXPECT_TRUE(vertex->isValid());
    }
}


TEST_F(TPGRepresentationTest, executeIndividual)
{
    Data::DataValue inputSource = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});
    auto representation = std::make_shared<Representations::TPG>(std::vector<Dimensions::Requirement>{inputType}, 3, 2, 10);


    // create lgp members.
    std::shared_ptr<Individual> member0 = std::make_shared<Individual>(memberRepresentation);
    std::unique_ptr<GraphBased::Genotype> memberGenotype0 = std::make_unique<GraphBased::Genotype>();
    std::unique_ptr<GraphBased::NodeGroup> memberGroup0 = std::make_unique<GraphBased::NodeGroup>();
    
    memberGroup0->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 2, 1, 5, 1, 2}));// R[1] = S[1] * S[2] = 3.0
    memberGroup0->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 3, 1, 0}));// R[0] = R[3] + S[0] = 1.0
    memberGenotype0->addNodeGroup(std::move(memberGroup0));
    member0->setGenotype(std::move(memberGenotype0));
    ASSERT_TRUE(member0->isValid()) << "Member should be valid";

    std::shared_ptr<Individual> member1 = std::make_shared<Individual>(memberRepresentation);
    std::unique_ptr<GraphBased::Genotype> memberGenotype1 = std::make_unique<GraphBased::Genotype>();
    std::unique_ptr<GraphBased::NodeGroup> memberGroup1 = std::make_unique<GraphBased::NodeGroup>();
    
    memberGroup1->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 2, 1, 0, 1, 0}));// R[0] = S[0] * S[0] = 1.0
    memberGroup1->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 1, 0, 0, 1, 3}));// R[0] = R[0] - S[3] = 2.0
    memberGenotype1->addNodeGroup(std::move(memberGroup1));
    member1->setGenotype(std::move(memberGenotype1));
    ASSERT_TRUE(member1->isValid()) << "Member should be valid";


    std::shared_ptr<Individual> member2 = std::make_shared<Individual>(memberRepresentation);
    std::unique_ptr<GraphBased::Genotype> memberGenotype2 = std::make_unique<GraphBased::Genotype>();
    std::unique_ptr<GraphBased::NodeGroup> memberGroup2 = std::make_unique<GraphBased::NodeGroup>();
    
    memberGroup2->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{4, 1, 1, 2, 1, 0}));// R[4] = S[2] - S[0] = 1.0
    memberGroup2->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 4, 1, 3}));// R[0] = R[4] + S[3] = 0.0
    memberGenotype2->addNodeGroup(std::move(memberGroup2));
    member2->setGenotype(std::move(memberGenotype2));
    ASSERT_TRUE(member2->isValid()) << "Member should be valid";

    std::vector<std::shared_ptr<const Individual>> memberPop{member0, member1, member2};



    // Tangled Individual
    std::shared_ptr<Individual> tangledIndiv = std::make_shared<Individual>(representation);
    std::unique_ptr<GraphBased::Genotype> tangledGenotype = std::make_unique<GraphBased::Genotype>();
    std::unique_ptr<GraphBased::NodeGroup> tangledGroup = std::make_unique<GraphBased::NodeGroup>();
    
    for(size_t i = 0; i < 3; i++) {
        std::unique_ptr<GraphBased::GPNode> node = std::make_unique<GraphBased::GPNode>();
        node->addValue(Data::DataValue::scalar(memberPop.at(i)));
        node->addValue(Data::DataValue::scalar<size_t>(i));
        tangledGroup->addNode(std::move(node));
    }
    tangledGenotype->addNodeGroup(std::move(tangledGroup));
    tangledIndiv->setGenotype(std::move(tangledGenotype));
    ASSERT_TRUE(tangledIndiv->isValid()) << "tangledIndiv should be valid";

    GraphBased::Genotype genotype;
    std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
    
    std::unique_ptr<GraphBased::GPNode> node0 = std::make_unique<GraphBased::GPNode>();
    node0->addValue(Data::DataValue::scalar(memberPop.at(1)));
    node0->addValue(Data::DataValue::scalar<std::shared_ptr<const Individual>>(tangledIndiv));
    group->addNode(std::move(node0));
    
    std::unique_ptr<GraphBased::GPNode> node1 = std::make_unique<GraphBased::GPNode>();
    node1->addValue(Data::DataValue::scalar(memberPop.at(2)));
    node1->addValue(Data::DataValue::scalar<size_t>(0));
    group->addNode(std::move(node1));
    
    std::unique_ptr<GraphBased::GPNode> node2 = std::make_unique<GraphBased::GPNode>();
    node2->addValue(Data::DataValue::scalar(memberPop.at(0)));
    node2->addValue(Data::DataValue::scalar<size_t>(2));
    group->addNode(std::move(node2));

    
    genotype.addNodeGroup(std::move(group));
    ASSERT_TRUE(representation->isValid(genotype)) << "Individual should be valid";

    size_t output;
    ASSERT_NO_THROW(output = tangledIndiv->execute({inputSource.view()}).getScalar<size_t>()) << "Execution of individual failed.";
    ASSERT_EQ(output, 1) << "Value is not correct.";
    ASSERT_NO_THROW(output = representation->execute(genotype, {inputSource.view()}).getScalar<size_t>()) << "Execution of individual failed.";
    ASSERT_EQ(output, 1) << "Value is not correct.";

    // The introns do not bid: without the first node, the best bid is the one of the last node. At least one node must bid.
    GraphBased::NodeGroup& nodes = genotype.getNodeGroup(0);
    nodes.getNode(0).setIsIntron(true);
    ASSERT_EQ(representation->execute(genotype, {inputSource.view()}).getScalar<size_t>(), 2);
    nodes.getNode(1).setIsIntron(true);
    nodes.getNode(2).setIsIntron(true);
    ASSERT_THROW(representation->execute(genotype, {inputSource.view()}), std::out_of_range);
    nodes.getNode(0).setIsIntron(false);

    std::cout<<representation->summary()<<std::endl;

    std::unique_ptr<Representations::Representation> clone = representation->cloneUniquePtr();
    ASSERT_EQ(representation->summary(), clone->summary()) << "Summaries should be equal";
    ASSERT_EQ(representation->execute(genotype, {inputSource.view()}), clone->execute(genotype, {inputSource.view()})) << "Execution returns should be equal";
}

TEST_F(TPGRepresentationTest, equalBids)
{
    const Data::DataValue inputSource = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});
    const Representations::TPG representation({inputType}, 3, 2, 10);

    // One member per bid: 1.0 (S[0] * S[0]), then NaN (R[1] / R[1], the registers being 0).
    std::vector<std::shared_ptr<const Individual>> members;
    for(const std::vector<size_t>& line: {std::vector<size_t>{0, 2, 1, 0, 1, 0}, std::vector<size_t>{0, 3, 0, 1, 0, 1}}) {
        members.push_back(std::make_shared<Individual>(memberRepresentation, GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(line))));
        ASSERT_TRUE(members.back()->isValid());
    }
    ASSERT_EQ(members.at(0)->execute({inputSource.view()}).getScalar<double>(), 1.0);
    ASSERT_TRUE(std::isnan(members.at(1)->execute({inputSource.view()}).getScalar<double>()));

    // The members of the three nodes, whose actions are 0, 1 and 2, and the expected action.
    const std::vector<std::pair<std::vector<size_t>, size_t>> cases{
        {{0, 0, 0}, 2}, // Equal bids: the last one wins.
        {{0, 0, 1}, 1}, // A NaN loses against any bid.
        {{1, 0, 1}, 1},
        {{1, 1, 1}, 2}  // Only NaN: they are equal.
    };
    for(const std::pair<std::vector<size_t>, size_t>& testCase: cases) {
        std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
        for(size_t action = 0; action < 3; action++) {
            std::unique_ptr<GraphBased::GPNode> node = std::make_unique<GraphBased::GPNode>();
            node->addValue(Data::DataValue::scalar(members.at(testCase.first.at(action))));
            node->addValue(Data::DataValue::scalar<size_t>(action));
            group->addNode(std::move(node));
        }
        const std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleGroupGenotype(std::move(group));
        EXPECT_EQ(representation.execute(*genotype, {inputSource.view()}).getScalar<size_t>(), testCase.second);
    }
}
