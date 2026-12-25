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

#include "representations/LGP.h"
#include "activationFunctions/argMax.h"
#include "activationFunctions/tanh.h"
#include "generators/numericGaussianGenerator.h"
#include "graphBased/genotypeGenerator.h"
#include "mutation/pointMutator.h"

#include "instructions/lambdaInstruction.h"

class LGPRepresentationTest : public ::testing::Test
{
  protected:
    Instructions::Set set;
    Dimensions::Requirement inputType;
    Dimensions::Requirement outputType;

    virtual void SetUp()
    {   
        auto add = [](double a, double b) -> double { return a + b; };
        auto minus = [](double a, double b) -> double { return a - b; };
        auto times = [](double a, double b) -> double { return a * b; };
        auto div = [](double a, double b) -> double { return a / b; };
        
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(add));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(minus));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(times));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(div));

        inputType = Dimensions::Requirement(Data::DataType::type<double>({4}));
        outputType = Dimensions::Requirement(Data::DataType::type<double>());
    }
};

TEST_F(LGPRepresentationTest, Constructor)
{
    Representations::LGP* representation;

    ASSERT_NO_THROW(representation = new Representations::LGP({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 5)) << "Constructor of Representation failed.";
    ASSERT_THROW(Representations::LGP({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({10}), 5, 10), std::runtime_error) << "Constructor of Representation should fail.";
    ASSERT_THROW(Representations::LGP({inputType}, Data::DataType::type<float>({8}), set, Data::DataType::type<float>({1}), 5, 10), std::runtime_error) << "The registers are double.";

    ASSERT_NO_THROW(representation->cloneUniquePtr()) << "Cloning should not fail";
    ASSERT_EQ(representation->getDetails(), "LGP(5 to 5 lines, 8 registers)");

    GraphBased::Genotype emptyGenotype;
    ASSERT_NO_THROW(representation->detectIntronNodes(emptyGenotype)) << "An empty genotype has no intron";

    ASSERT_NO_THROW(delete representation) << "Destructor of Representation failed.";
}

TEST_F(LGPRepresentationTest, getGenotypeConstraint)
{
    size_t nbRegisters = 8;
    Representations::LGP representation({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 5, 10);
    const GraphBased::GenotypeConstraint& constraint = representation.getGenotypeConstraint();

    ASSERT_EQ(constraint.size(), 1) << "Size of constraint should be 1";
    ASSERT_EQ(constraint.getRangeAt(0).first, 5) << "Low range should be 5";
    ASSERT_EQ(constraint.getRangeAt(0).second, 10) << "Low range should be 5";

    const GraphBased::NodeConstraint& nodeConstraint = constraint.getNodeConstraintAt(0);
    ASSERT_EQ(nodeConstraint.size(), 6) << "Size should be 6";

    ASSERT_TRUE(nodeConstraint.getConstraintAt(0) == Constraints::NumericRange<size_t>(0, nbRegisters - 1)) << "Should be compatible";
    ASSERT_TRUE(nodeConstraint.getConstraintAt(1) == Constraints::NumericRange<size_t>(0, set.getNbInstructions() - 1)) << "Should be compatible";
    ASSERT_TRUE(nodeConstraint.getConstraintAt(2) == Constraints::NumericRange<size_t>(0, 1)) << "Should be compatible";
    ASSERT_TRUE(nodeConstraint.getConstraintAt(3) == Constraints::NumericRange<size_t>(0, nbRegisters - 1)) << "Should be compatible";
    ASSERT_TRUE(nodeConstraint.getConstraintAt(4) == Constraints::NumericRange<size_t>(0, 1)) << "Should be compatible";
    ASSERT_TRUE(nodeConstraint.getConstraintAt(5) == Constraints::NumericRange<size_t>(0, nbRegisters - 1)) << "Should be compatible";
}

TEST_F(LGPRepresentationTest, naiveGenotypeGenerator)
{
    Representations::LGP representation({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 5, 10);
    RNG::RNG rng;

    auto generator = representation.getGenotypeConstraint().makeGenerator();
    
    ASSERT_EQ(generator->size(), 1) << "Size of generator should be 1";
    ASSERT_EQ(generator->getMutationRangeAt(0).first, 5) << "Low range should be 5";
    ASSERT_EQ(generator->getMutationRangeAt(0).second, 10) << "Low range should be 5";
    ASSERT_EQ(generator->getInitRangeAt(0).first, 5) << "Low range should be 5";
    ASSERT_EQ(generator->getInitRangeAt(0).second, 10) << "Low range should be 5";

    const GraphBased::NodeGenerator& nodeGen = generator->getNodeGeneratorAt(0);
    ASSERT_EQ(nodeGen.size(), 6) << "Size should be 6";

    size_t value;
    for(size_t idx = 0; idx < 1000; idx++) {
        ASSERT_TRUE(nodeGen.getGeneratorAt(0).initialize(rng).getScalar<size_t>() < 8);
        ASSERT_TRUE(nodeGen.getGeneratorAt(1).initialize(rng).getScalar<size_t>() < set.getNbInstructions());
        ASSERT_TRUE(nodeGen.getGeneratorAt(2).initialize(rng).getScalar<size_t>() < 2);
        ASSERT_TRUE(nodeGen.getGeneratorAt(3).initialize(rng).getScalar<size_t>() < 8);
        ASSERT_TRUE(nodeGen.getGeneratorAt(4).initialize(rng).getScalar<size_t>() < 2);
        ASSERT_TRUE(nodeGen.getGeneratorAt(5).initialize(rng).getScalar<size_t>() < 8);
    }
}


TEST_F(LGPRepresentationTest, executeIndividual)
{
    Data::DataValue inputSource = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});

    Representations::LGP representation({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 5, 10);

    GraphBased::Genotype genotype;
    std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
    
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 2, 1, 5, 1, 2}));// R[1] = S[1] * S[2] = 3.0
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{2, 0, 0, 3, 1, 0}));// R[2] = R[3] + S[0] = 1.0
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{2, 3, 0, 2, 0, 2}));// R[2] = R[2] / R[2] = 1.0 / 1.0 = 1.0
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 1, 1, 2, 1, 1}));// R[0] = S[2] - S[1] = 0.5
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 0, 0, 2}));// R[0] = R[0] - R[2] = 0.5 + 1 = 1.5

    genotype.addNodeGroup(group->cloneUniquePtr());

    ASSERT_TRUE(representation.isValid(genotype)) << "Individual should be valid";

    ASSERT_NO_THROW(representation.execute(genotype, {inputSource.view()})) << "Execution of individual failed.";
    Data::DataValue output = representation.execute(genotype, {inputSource.view()});
    ASSERT_EQ(output.getScalar<double>(), 1.5) << "Value is not correct.";

    // R[0] = R[0] + R[0] = -1, but set as intron

    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 0, 0, 0}, true));
    genotype.setNodeGroup(group->cloneUniquePtr(), 0);
    ASSERT_NO_THROW(output = representation.execute(genotype, {inputSource.view()})) << "Execution of individual failed.";
    ASSERT_EQ(output.getScalar<double>(), 1.5) << "Value is not correct.";
}

TEST_F(LGPRepresentationTest, detectIntronNodes)
{
    Representations::LGP representation({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 4);
    GraphBased::Genotype genotype;
    std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();

    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 0, 1, 0, 1, 1})); // R[1] = S[0] + S[0] -> intron
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 0, 1, 1, 1, 2})); // R[1] = S[1] + S[2] -> not intron
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{2, 0, 1, 0, 0, 1})); // R[2] = S[0] + R[1] -> intron
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 1, 1, 0}, true)); // R[0] = R[1] + S[0] -> not intron
    genotype.addNodeGroup(std::move(group));

    representation.detectIntronNodes(genotype);

    const GraphBased::NodeGroup& instructions = genotype.getNodeGroup(0);
    EXPECT_TRUE(instructions.getNode(0).getIsIntron());
    EXPECT_FALSE(instructions.getNode(1).getIsIntron());
    EXPECT_TRUE(instructions.getNode(2).getIsIntron());
    EXPECT_FALSE(instructions.getNode(3).getIsIntron());
}

TEST_F(LGPRepresentationTest, detectIntronNodesWithArrayInstructions)
{
    // R[x] = R[y] + R[z] (index 0), and R[x] = sum of the array of 2 registers starting at R[y] (index 1).
    Instructions::Set arraySet;
    arraySet.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) -> double { return a + b; }));
    arraySet.add(std::make_shared<Instructions::LambdaInstruction<double, const double[2]>>([](const double a[2]) -> double { return a[0] + a[1]; }));

    // Registers of one dimension: the array at index 1 is R[1] and R[2].
    {
        Representations::LGP representation({inputType}, Data::DataType::type<double>({8}), arraySet, Data::DataType::type<double>({1}), 4);
        GraphBased::Genotype genotype;
        std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{4, 0, 0, 5, 0, 6})); // R[4] = R[5] + R[6] -> intron
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 0, 0, 5, 0, 6})); // R[1] = R[5] + R[6] -> read by the sum
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{2, 0, 0, 5, 0, 6})); // R[2] = R[5] + R[6] -> read by the sum
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 1, 0, 1, 0, 0})); // R[0] = R[1] + R[2] -> output
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{3, 1, 0, 0, 0, 0})); // R[3] = R[0] + R[1] -> intron
        genotype.addNodeGroup(std::move(group));
        representation.detectIntronNodes(genotype);

        const GraphBased::NodeGroup& instructions = genotype.getNodeGroup(0);
        EXPECT_TRUE(instructions.getNode(0).getIsIntron());
        EXPECT_FALSE(instructions.getNode(1).getIsIntron());
        EXPECT_FALSE(instructions.getNode(2).getIsIntron());
        EXPECT_FALSE(instructions.getNode(3).getIsIntron());
        EXPECT_TRUE(instructions.getNode(4).getIsIntron());
    }

    // Registers of 2 x 4: an array of 2 fits at 3 positions per row, so the index 3 is the start of the second row, R[1][0] and R[1][1]
    // (the registers 4 and 5), and not the registers 3 and 4.
    {
        Representations::LGP representation({inputType}, Data::DataType::type<double>({2, 4}), arraySet, Data::DataType::type<double>({1}), 4);
        GraphBased::Genotype genotype;
        std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{4, 0, 0, 6, 0, 7})); // register 4 -> read by the sum
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{5, 0, 0, 6, 0, 7})); // register 5 -> read by the sum
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{3, 0, 0, 6, 0, 7})); // register 3 -> intron
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 1, 0, 3, 0, 0})); // register 0 = registers 4 + 5 -> output
        genotype.addNodeGroup(std::move(group));
        representation.detectIntronNodes(genotype);

        const GraphBased::NodeGroup& instructions = genotype.getNodeGroup(0);
        EXPECT_FALSE(instructions.getNode(0).getIsIntron());
        EXPECT_FALSE(instructions.getNode(1).getIsIntron());
        EXPECT_TRUE(instructions.getNode(2).getIsIntron());
        EXPECT_FALSE(instructions.getNode(3).getIsIntron());
    }
}

TEST_F(LGPRepresentationTest, weights)
{
    // Without weights, the genotype only has instructions. With weights, it has a second group, and the operands one more source.
    const Representations::LGP representation({inputType}, Data::DataType::type<double>({2}), set, Data::DataType::type<double>({1}), 2, 5, "LGP", "#922DB4", 9);
    const GraphBased::GenotypeConstraint& constraint = representation.getGenotypeConstraint();
    ASSERT_EQ(constraint.size(), 2);
    EXPECT_EQ(constraint.getRangeAt(1), std::make_pair(size_t{9}, size_t{9}));
    EXPECT_TRUE(constraint.getNodeConstraintAt(1).getConstraintAt(0) == Constraints::NumericRange<double>(-1.0, 1.0));
    EXPECT_TRUE(constraint.getNodeConstraintAt(0).getConstraintAt(2) == Constraints::NumericRange<size_t>(0, 2)) << "Registers, input, weights";
    EXPECT_TRUE(constraint.getNodeConstraintAt(0).getConstraintAt(3) == Constraints::NumericRange<size_t>(0, 8)) << "Every weight can be read";
    EXPECT_EQ(representation.getDetails(), "LGP(2 to 5 lines, 2 registers, 9 weights)");
    EXPECT_EQ(representation.cloneUniquePtr()->getGenotypeConstraint().size(), 2) << "A clone keeps its weights";
}

TEST_F(LGPRepresentationTest, executeWithWeights)
{
    const Data::DataValue inputSource = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});
    const Representations::LGP representation({inputType}, Data::DataType::type<double>({2}), set, Data::DataType::type<double>({1}), 2, 5, "LGP", "#922DB4", 3);

    GraphBased::Genotype genotype;
    std::unique_ptr<GraphBased::NodeGroup> instructions = std::make_unique<GraphBased::NodeGroup>();
    instructions->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 2, 1, 2, 2, 1})); // R[1] = S[2] * W[1] = 1.0
    instructions->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 1, 2, 3})); // R[0] = R[1] + W[3 % 3] = 0.75
    genotype.addNodeGroup(std::move(instructions));
    EXPECT_FALSE(representation.isValid(genotype)) << "The weights are missing";

    std::unique_ptr<GraphBased::NodeGroup> weights = std::make_unique<GraphBased::NodeGroup>();
    for(const double weight: {-0.25, 0.5, 1.0}) {
        weights->addNode(std::make_unique<GraphBased::GPNode>(std::vector<double>{weight}));
    }
    genotype.addNodeGroup(std::move(weights));
    EXPECT_TRUE(representation.isValid(genotype));
    EXPECT_EQ(representation.execute(genotype, {inputSource.view()}).getScalar<double>(), 0.75);

    // Reading a weight does not make the instructions introns, and a weight never read is not one.
    representation.detectIntronNodes(genotype);
    EXPECT_FALSE(genotype.getNodeGroup(0).getNode(0).getIsIntron());
    EXPECT_FALSE(genotype.getNodeGroup(0).getNode(1).getIsIntron());
    EXPECT_FALSE(genotype.getNodeGroup(1).getNode(2).getIsIntron());
    EXPECT_EQ(representation.execute(genotype, {inputSource.view()}).getScalar<double>(), 0.75);

    // A weight out of its range is refused.
    genotype.getNodeGroup(1).getNode(0).setValue(0, Data::DataValue::scalar<double>(1.5));
    EXPECT_FALSE(representation.isValid(genotype));
}

TEST_F(LGPRepresentationTest, onlyTheDeclaredPartOfAnInputIsRead)
{
    // The input is declared with 4 values, the index 5 is the value 5 % 4 = 1, even if more values are given.
    const Representations::LGP representation({inputType}, Data::DataType::type<double>({2}), set, Data::DataType::type<double>({1}), 1);
    const std::unique_ptr<GraphBased::Genotype> genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 1, 5, 0, 1})); // R[0] = S[5] + R[1]
    const Data::DataValue declared = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});
    const Data::DataValue larger = Data::DataValue::array1d<double[7]>({1.0, 1.5, 2.0, -1.0, 7.0, 8.0, 9.0});
    EXPECT_EQ(representation.execute(*genotype, {declared.view()}).getScalar<double>(), 1.5);
    EXPECT_EQ(representation.execute(*genotype, {larger.view()}).getScalar<double>(), 1.5);
}

TEST_F(LGPRepresentationTest, arrayOperandsDoNotReadTheWeights)
{
    Instructions::Set arraySet;
    arraySet.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) -> double { return a + b; }));
    arraySet.add(std::make_shared<Instructions::LambdaInstruction<double, const double[2]>>([](const double a[2]) -> double { return a[0] + a[1]; }));
    const Representations::LGP representation({inputType}, Data::DataType::type<double>({2}), arraySet, Data::DataType::type<double>({1}), 2, 2, "LGP", "#922DB4", 2,
                                              Constraints::NumericRange<double>::between(0.0, 2.0));

    const Data::DataValue inputSource = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});
    GraphBased::Genotype genotype;
    std::unique_ptr<GraphBased::NodeGroup> instructions = std::make_unique<GraphBased::NodeGroup>();
    instructions->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 0, 1, 1, 2, 0})); // R[1] = S[1] + W[0] = 2.0
    instructions->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 1, 2, 0, 0, 0})); // R[0] = R[0] + R[1]: the weights are not an array
    genotype.addNodeGroup(std::move(instructions));
    std::unique_ptr<GraphBased::NodeGroup> weights = std::make_unique<GraphBased::NodeGroup>();
    weights->addNode(std::make_unique<GraphBased::GPNode>(std::vector<double>{0.5}));
    weights->addNode(std::make_unique<GraphBased::GPNode>(std::vector<double>{1.5}));
    genotype.addNodeGroup(std::move(weights));
    EXPECT_TRUE(representation.isValid(genotype));
    EXPECT_EQ(representation.execute(genotype, {inputSource.view()}).getScalar<double>(), 2.0);
}

TEST_F(LGPRepresentationTest, evolutionOfTheWeights)
{
    // The naive generator creates the weights in their range, and the mutation changes them without changing their number.
    const Representations::LGP representation({inputType}, Data::DataType::type<double>({2}), set, Data::DataType::type<double>({1}), 2, 5, "LGP", "#922DB4", 4);
    const std::unique_ptr<GraphBased::GenotypeGenerator> generator = representation.getGenotypeConstraint().makeGenerator();
    const Mutation::PointMutator mutator(1.0, 0.5, 0.5, 0.0);
    RNG::RNG rng;
    std::unique_ptr<GraphBased::Genotype> genotype = mutator.initRandomGenotype(*generator, rng);
    ASSERT_TRUE(representation.isValid(*genotype));
    for(size_t idx = 0; idx < 50; idx++) {
        std::unique_ptr<GraphBased::Genotype> mutated = mutator.mutateGenotype(*genotype, *generator, rng);
        ASSERT_TRUE(representation.isValid(*mutated));
        EXPECT_TRUE(mutated->getNodeGroup(1) != genotype->getNodeGroup(1));
        genotype = std::move(mutated);
    }
}

TEST_F(LGPRepresentationTest, gaussianMutationOfTheWeights)
{
    // The instructions keep their default generator, the weights have a Gaussian one.
    const Representations::LGP representation({inputType}, Data::DataType::type<double>({2}), set, Data::DataType::type<double>({1}), 2, 5, "LGP", "#922DB4", 4);
    const std::unique_ptr<GraphBased::GenotypeGenerator> naive = representation.getGenotypeConstraint().makeGenerator();
    GraphBased::NodeGenerator weights;
    weights.addGenerator(Generators::NumericGaussianGenerator<double>(-1.0, 1.0, 0.001));
    GraphBased::GenotypeGenerator generator;
    generator.addNodeGenerator(naive->getNodeGeneratorAt(0), naive->getMutationRangeAt(0));
    generator.addFixRangeNodeGenerator(weights, 4);

    const Mutation::PointMutator mutator(1.0, 0.5, 0.5, 0.0);
    RNG::RNG rng;
    const std::unique_ptr<GraphBased::Genotype> genotype = mutator.initRandomGenotype(generator, rng);
    const std::unique_ptr<GraphBased::Genotype> mutated = mutator.mutateGenotype(*genotype, generator, rng);
    ASSERT_TRUE(representation.isValid(*genotype));
    ASSERT_TRUE(representation.isValid(*mutated));
    for(size_t idx = 0; idx < 4; idx++) {
        const double before = genotype->getNodeGroup(1).getNode(idx).getValue(0).getScalar<double>();
        const double after = mutated->getNodeGroup(1).getNode(idx).getValue(0).getScalar<double>();
        EXPECT_NE(after, before);
        EXPECT_NEAR(after, before, 0.01) << "The weight is adjusted, not drawn again";
    }
}

TEST_F(LGPRepresentationTest, compatibilityCheck) 
{

    GraphBased::Genotype genotype;
    std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
    
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{1, 2, 1, 5, 1, 2}));// R[1] = S[1] * S[2] = 3.0
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{2, 0, 0, 3, 1, 0}));// R[2] = R[3] + S[0] = 1.0
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{2, 3, 0, 2, 0, 2}));// R[2] = R[2] / R[2] = 1.0 / 1.0 = 1.0
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 1, 1, 2, 1, 1}));// R[0] = S[2] - S[1] = 0.5
    group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{0, 0, 0, 0, 0, 2}));// R[0] = R[0] - R[2] = 0.5 + 1 = 1.5

    genotype.addNodeGroup(std::move(group));
    
    Dimensions::Requirement inputType = Dimensions::Requirement(Data::DataType::type<double>({4}), Constraints::NumericRange<double>::between(-3.0, 3.0));
    Data::DataValue inputSource = Data::DataValue::array1d<double[4]>({1.0, 1.5, 2.0, -1.0});

    Representations::LGP representation({inputType}, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({5}), 5, 10);

    std::string text = representation.summary();
    
    EXPECT_NE(text.find("Layer 1: LGP"), std::string::npos);
    EXPECT_NE(text.find("Overall: VALID"), std::string::npos);

    
    Dimensions::Requirement inputTypeEnv = Dimensions::Requirement(Data::DataType::type<double>({4}), Constraints::NumericRange<double>::between(-1.0, 1.0));
    Dimensions::Requirement outputTypeEnv = Dimensions::Requirement(Data::DataType::type<double>(),Constraints::NumericRange<double>::between(-1.0, 1.0));
    ASSERT_TRUE(inputTypeEnv.isCompatibleWith(representation.getDimensionFlow().getInputDimensions().at(0))) << "Representation should be compatible with environment output";
    ASSERT_FALSE(representation.getDimensionFlow().isCompatibleWith(outputTypeEnv)) << "Representation should not be compatible with environment output";
    ASSERT_TRUE(representation.execute(genotype, {inputSource.view()}) == Data::DataValue::array1d<double[5]>({1.5, 3.0, 1.0, 0.0, 0.0})) << "Values should be equal";

    representation.addOutputFunction(std::make_unique<ActivationFunctions::Tanh<double>>(representation.getDimensionFlow().getOutputDimension()));
    text = representation.summary();
    EXPECT_NE(text.find("Layer 2: TanH"), std::string::npos);
    EXPECT_NE(text.find("Overall: VALID"), std::string::npos);

    ASSERT_TRUE(inputTypeEnv.isCompatibleWith(representation.getDimensionFlow().getInputDimensions().at(0))) << "Representation should be compatible with environment output";
    ASSERT_TRUE(representation.getDimensionFlow().isCompatibleWith(outputTypeEnv)) << "Representation should now be compatible with environment output";
    ASSERT_TRUE(representation.execute(genotype, {inputSource.view()}) == Data::DataValue::array1d<double[5]>({std::tanh(1.5), std::tanh(3.0), std::tanh(1.0), 0.0, 0.0})) << "Values should be equal";

    representation.addOutputFunction(std::make_unique<ActivationFunctions::ArgMax<double>>(representation.getDimensionFlow().getOutputDimension()));
    text = representation.summary();
    EXPECT_NE(text.find("Layer 3: ArgMax"), std::string::npos);
    EXPECT_NE(text.find("Overall: VALID"), std::string::npos);
    
    ASSERT_TRUE(inputTypeEnv.isCompatibleWith(representation.getDimensionFlow().getInputDimensions().at(0))) << "Representation should be compatible with environment output";
    ASSERT_FALSE(representation.getDimensionFlow().isCompatibleWith(outputTypeEnv)) << "Representation should not be compatible with environment output";
    ASSERT_TRUE(representation.execute(genotype, {inputSource.view()}) == Data::DataValue::scalar<size_t>(1u)) << "Values should be equal";

    std::unique_ptr<Representations::Representation> clone = representation.cloneUniquePtr();
    ASSERT_EQ(representation.summary(), clone->summary()) << "Summaries should be equal";
    ASSERT_EQ(representation.execute(genotype, {inputSource.view()}), clone->execute(genotype, {inputSource.view()})) << "Execution returns should be equal";
}

TEST_F(LGPRepresentationTest, CheckWrongInstructionIgnored) 
{
    Dimensions::Requirement inputType = Dimensions::Requirement(Data::DataType::type<double>({4}), Constraints::NumericRange<double>::between(-3.0, 3.0));
    Data::DataValue inputSource0 = Data::DataValue::zeros<double>({16, 16});
    Data::DataValue inputSource1 = Data::DataValue::zeros<float>({16, 16});
    Data::DataValue inputSource2 = Data::DataValue::zeros<int>({16, 16});
    Data::DataValue inputSource3 = Data::DataValue::zeros<double>({16});
    Data::DataValue inputSource4 = Data::DataValue::zeros<float>({16});
    Data::DataValue inputSource5 = Data::DataValue::zeros<int>({16});
    Data::DataValue inputSource6 = Data::DataValue::zeros<double>();
    Data::DataValue inputSource7 = Data::DataValue::zeros<float>();
    Data::DataValue inputSource8 = Data::DataValue::zeros<int>();
    std::vector<Data::DataView> inputSources = {
        inputSource0.view(), inputSource1.view(), inputSource2.view(),
        inputSource3.view(), inputSource4.view(), inputSource5.view(),
        inputSource6.view(), inputSource7.view(), inputSource8.view()
    };

    std::vector<Dimensions::Requirement> inputTypes;
    for(auto source: inputSources) {
        inputTypes.push_back(Dimensions::Requirement(source.getType()));
    }

    
    Instructions::Set customSet;
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, double>>([](double a) -> double { return 1.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, float>>([](float a) -> double { return 2.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, int>>([](int a) -> double { return 3.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, const double[16][16]>>([](const double a[16][16]) -> double { return 4.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, const float[16][16]>>([](const float a[16][16]) -> double { return 5.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double[4], const int[16][16]>>([](const int a[16][16]) { 
        return Data::DataValue::array1d<double[4]>({6.0, 7.0, 8.0, 9.0}); }));

    Representations::LGP representation(inputTypes, Data::DataType::type<double>({16}), customSet, Data::DataType::type<double>({16}), 1, 10);
    ASSERT_EQ(representation.getInstructionSet().getNbInstructions(), 6) << "All instruction should have been kept";

    customSet.add(std::make_shared<Instructions::LambdaInstruction<float, double, double>>([](double a, double b) -> double { return 6.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double[17], double, double>>([](double a, double b) { return Data::DataValue::zeros<double>({17}); }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, const double[16][17], const double[16][16]>>([](const double a[16][17], const double b[16][16]) -> double { return 8.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, const float[16][17], const int[16][16]>>([](const float a[16][17], const int b[16][16]) -> double { return 9.0; }));
    customSet.add(std::make_shared<Instructions::LambdaInstruction<double, const float[16][16], const int[16][17]>>([](const float a[16][16], const int b[16][17]) -> double { return 10.0; }));


    Representations::LGP representation1(inputTypes, Data::DataType::type<double>({16}), customSet, Data::DataType::type<double>({16}), 1, 10);
    ASSERT_EQ(representation1.getInstructionSet().getNbInstructions(), 6) << "All instruction should have been kept";

    // Should throw
    Instructions::Set smallSet;
    smallSet.add(std::make_shared<Instructions::LambdaInstruction<double, float>>([](double a) -> double { return 2.0; }));
    ASSERT_THROW(Representations::LGP({Dimensions::Requirement(Data::DataType::type<std::string>({8}))}, Data::DataType::type<double>({16}), smallSet, Data::DataType::type<double>({16}), 1, 10), std::runtime_error) << "Should throw because set is empty";

    // Should never throw!
    std::unique_ptr<GraphBased::Genotype> genotype;
    for(size_t idx0 = 0; idx0 < 16; idx0++) { // NbRegisters
        for(size_t idx1 = 0; idx1 < 6; idx1++) { // NbInstructions
            for(size_t idx2 = 0; idx2 < 10; idx2++) { // NbInputTypes
                for(size_t idx3 = 0; idx3 < 16*16; idx3++) { // NbAddressSpace
                    genotype = GraphBased::Genotype::singleNodeGenotype(std::make_unique<GraphBased::GPNode>(std::vector<size_t>{idx0, idx1, idx2, idx3}));
                    ASSERT_NO_THROW(representation.execute(*genotype, inputSources));
                    if(idx1 < 5) {
                        EXPECT_EQ(representation.execute(*genotype, inputSources).getData<double>()[idx0], double(idx1 + 1));
                    } else {
                        EXPECT_EQ(representation.execute(*genotype, inputSources).getData<double>()[idx0 % 13], 6.0);
                        EXPECT_EQ(representation.execute(*genotype, inputSources).getData<double>()[idx0 % 13 + 1], 7.0);
                        EXPECT_EQ(representation.execute(*genotype, inputSources).getData<double>()[idx0 % 13 + 2], 8.0);
                        EXPECT_EQ(representation.execute(*genotype, inputSources).getData<double>()[idx0 % 13 + 3], 9.0);
                    }
                }
            }
        }
    }
}