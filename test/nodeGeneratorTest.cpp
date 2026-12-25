
#include <fstream>
#include <gtest/gtest.h>

#include "graphBased/nodeGenerator.h"
#include "graphBased/genotypeGenerator.h"

#include "generators/numericUniformGenerator.h"

TEST(NodeGeneratorTest, Constructor) 
{
    GraphBased::NodeGenerator* nodeGenerator = nullptr;

    ASSERT_NO_THROW(nodeGenerator = new GraphBased::NodeGenerator()) << "Creation of generator failed";
    
    ASSERT_NO_THROW(delete nodeGenerator) << "Destructor of generator failed.";
}

TEST(NodeGeneratorTest, addValue) {
    GraphBased::NodeGenerator nodeGenerator;

    ASSERT_EQ(nodeGenerator.size(), 0) << "Size of the generator should be 0";
    ASSERT_THROW(nodeGenerator.getGeneratorAt(0), std::runtime_error) << "Getting a generator with empty generator should fail";

    ASSERT_NO_THROW(nodeGenerator.addGenerator(Generators::NumericUniformGenerator<int>(1, 1))) << "Should not have fail to add generator";
    ASSERT_EQ(nodeGenerator.size(), 1) << "Size of the generator should be 0";

    RNG::RNG rng;
    Data::DataValue value = Data::DataValue::scalar<int>(1);
    ASSERT_EQ(nodeGenerator.getGeneratorAt(0).initialize(rng), value) << "Value should be 0";

    std::unique_ptr<GraphBased::NodeGenerator> clone = nodeGenerator.cloneUniquePtr();
    ASSERT_EQ(clone->getGeneratorAt(0).initialize(rng), value) << "Value should be 0";
}



TEST(GenotypeGeneratorTest, Constructor) 
{
    GraphBased::GenotypeGenerator* genotypeGenerator = nullptr;
    GraphBased::GenotypeGenerator* genotypeGenerator1 = nullptr;

    GraphBased::NodeGenerator nodeGenerator;

    ASSERT_NO_THROW(genotypeGenerator = new GraphBased::GenotypeGenerator()) << "Creation of generator failed";
    ASSERT_NO_THROW(genotypeGenerator1 = new GraphBased::GenotypeGenerator(nodeGenerator, {1, 2})) << "Creation of generator failed";
    
    ASSERT_NO_THROW(delete genotypeGenerator) << "Destructor of generator failed.";
    ASSERT_NO_THROW(delete genotypeGenerator1) << "Destructor of generator failed.";

}

TEST(GenotypeGeneratorTest, addValue) {
    GraphBased::GenotypeGenerator genotypeGenerator;
    ASSERT_EQ(genotypeGenerator.size(), 0) << "Size of genotypeGenerator mismatch.";

    GraphBased::NodeGenerator nodeGenerator0;
    ASSERT_THROW(genotypeGenerator.addFixRangeNodeGenerator(nodeGenerator0, 1), std::runtime_error) << "Should have failed with empty value.";

    
    nodeGenerator0.addGenerator(Generators::NumericUniformGenerator<int>(1, 1));
    nodeGenerator0.addGenerator(Generators::NumericUniformGenerator<int>(42, 42)); 
    ASSERT_NO_THROW(genotypeGenerator.addNodeGenerator(nodeGenerator0, {1, 5}, {6, 10})) << "Should not have failed.";
    ASSERT_EQ(genotypeGenerator.size(), 1) << "Size of genotypeGenerator mismatch.";

    GraphBased::NodeGenerator nodeGenerator1;
    nodeGenerator1.addGenerator(Generators::NumericUniformGenerator<int>(1, 42)); 
    ASSERT_NO_THROW(genotypeGenerator.addFixRangeNodeGenerator(nodeGenerator1, 5)) << "Should not have failed.";
    

    Data::DataValue valueMin = Data::DataValue::scalar<int>(1);
    Data::DataValue valueMax = Data::DataValue::scalar<int>(42);
    const GraphBased::NodeGenerator& nodeGeneratorGet0 = genotypeGenerator.getNodeGeneratorAt(0);
    const GraphBased::NodeGenerator& nodeGeneratorGet1 = genotypeGenerator.getNodeGeneratorAt(1);
    ASSERT_EQ(nodeGeneratorGet0.size(), 2) << "Size should be equal";
    ASSERT_EQ(nodeGeneratorGet1.size(), 1) << "Size should be equal";

    RNG::RNG rng;
    ASSERT_TRUE(nodeGeneratorGet0.getGeneratorAt(0).initialize(rng) == valueMin) << "Value should be the same";
    ASSERT_TRUE(nodeGeneratorGet0.getGeneratorAt(1).initialize(rng) == valueMax) << "Value should be the same";
    Data::DataValue sampled = nodeGeneratorGet1.getGeneratorAt(0).initialize(rng);
    ASSERT_TRUE(sampled.getScalar<int>() >= 1 || sampled.getScalar<int>() <= 42) << "Value should be accepted";

    ASSERT_THROW(genotypeGenerator.getNodeGeneratorAt(2), std::runtime_error) << "Should have failed with out of range.";
    ASSERT_THROW(genotypeGenerator.getMutationRangeAt(2), std::runtime_error) << "Should have failed with out of range.";
    ASSERT_THROW(genotypeGenerator.getInitRangeAt(2), std::runtime_error) << "Should have failed with out of range.";
}

TEST(GenotypeGeneratorTest, clone)
{
    GraphBased::NodeGenerator nodeGenerator;
    nodeGenerator.addGenerator(Generators::NumericUniformGenerator<int>(42, 42));
    GraphBased::GenotypeGenerator genotypeGenerator;
    genotypeGenerator.addNodeGenerator(nodeGenerator, {1, 5}, {6, 10});

    const std::unique_ptr<GraphBased::GenotypeGenerator> clone = genotypeGenerator.cloneUniquePtr();
    RNG::RNG rng;
    ASSERT_EQ(clone->size(), 1U);
    EXPECT_EQ(clone->getNodeGeneratorAt(0).getGeneratorAt(0).initialize(rng), Data::DataValue::scalar<int>(42));
    EXPECT_EQ(clone->getMutationRangeAt(0), (std::pair<size_t, size_t>(1, 5)));
    EXPECT_EQ(clone->getInitRangeAt(0), (std::pair<size_t, size_t>(6, 10)));
}
