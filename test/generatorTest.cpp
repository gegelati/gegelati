#include <cmath>
#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "constraints/numericRange.h"
#include "evaluation/dataset.h"
#include "generators/individualValueArchiveGenerator.h"
#include "generators/individualValueGenerator.h"
#include "generators/listUniformGenerator.h"
#include "generators/multiGenerator.h"
#include "generators/numericGaussianGenerator.h"
#include "generators/numericUniformGenerator.h"
#include "graphBased/genotypeConstraint.h"
#include "graphBased/nodeConstraint.h"
#include "individual.h"
#include "mutation/pointMutator.h"
#include "representations/representation.h"

TEST(NumericUniformGeneratorTest, initializeMutateAndClone)
{
    RNG::RNG rng;
    const Generators::NumericUniformGenerator<int> generator(10, 20);
    const std::unique_ptr<Generators::DataValueGenerator> clone = generator.cloneUniquePtr();

    for(size_t idx = 0; idx < 100; idx++) {
        const Data::DataValue value = generator.initialize(rng);
        ASSERT_EQ(value.getElementType(), typeid(int));
        ASSERT_TRUE(value.getScalar<int>() >= 10 && value.getScalar<int>() <= 20) << value.getScalar<int>();

        // By default, a mutation draws a new value.
        const int mutated = generator.mutate(value, rng).getScalar<int>();
        ASSERT_TRUE(mutated >= 10 && mutated <= 20) << mutated;

        const int cloned = clone->initialize(rng).getScalar<int>();
        ASSERT_TRUE(cloned >= 10 && cloned <= 20) << cloned;
    }

    const double sampled = Generators::NumericUniformGenerator<double>(1.5, 3.5).initialize(rng).getScalar<double>();
    EXPECT_TRUE(sampled >= 1.5 && sampled <= 3.5) << sampled;
}

TEST(NumericGaussianGeneratorTest, mutatesByGaussianChanges)
{
    RNG::RNG rng;
    const Generators::NumericGaussianGenerator<double> generator(-10.0, 10.0, 0.1);
    const std::unique_ptr<Generators::DataValueGenerator> clone = generator.cloneUniquePtr();
    const Data::DataValue current = Data::DataValue::scalar<double>(2.0);

    // The changes have the requested mean and standard deviation, also with a clone.
    for(const Generators::DataValueGenerator* tested: std::vector<const Generators::DataValueGenerator*>{&generator, clone.get()}) {
        const size_t nbSamples = 20000;
        double sum = 0.0;
        double sumSquares = 0.0;
        for(size_t idx = 0; idx < nbSamples; idx++) {
            const double change = tested->mutate(current, rng).getScalar<double>() - 2.0;
            sum += change;
            sumSquares += change * change;
        }
        EXPECT_NEAR(sum / nbSamples, 0.0, 0.005);
        EXPECT_NEAR(std::sqrt(sumSquares / nbSamples), 0.1, 0.005);
    }
    EXPECT_EQ(current.getScalar<double>(), 2.0) << "The current value is not modified";
}

TEST(NumericGaussianGeneratorTest, staysInTheBounds)
{
    RNG::RNG rng;
    const Generators::NumericGaussianGenerator<float> generator(-1.0f, 1.0f, 5.0f);
    bool isMaxReached = false;
    for(size_t idx = 0; idx < 200; idx++) {
        const float created = generator.initialize(rng).getScalar<float>();
        ASSERT_TRUE(created >= -1.0f && created <= 1.0f) << created;
        const float mutated = generator.mutate(Data::DataValue::scalar<float>(created), rng).getScalar<float>();
        ASSERT_TRUE(mutated >= -1.0f && mutated <= 1.0f) << mutated;
        isMaxReached = isMaxReached || mutated == 1.0f;
    }
    EXPECT_TRUE(isMaxReached) << "A value out of the bounds is replaced by the nearest bound";

    EXPECT_THROW(Generators::NumericGaussianGenerator<double>(-1.0, 1.0, 0.0), std::invalid_argument);
    EXPECT_THROW(Generators::NumericGaussianGenerator<double>(-1.0, 1.0, -0.1), std::invalid_argument);
}

TEST(ListUniformGeneratorTest, initializeAndClone)
{
    RNG::RNG rng;
    std::vector<std::string> values = {"first", "second", "third"};
    const Generators::ListUniformGenerator<std::string> generator(values);
    values.clear();
    const std::unique_ptr<Generators::DataValueGenerator> clone = generator.cloneUniquePtr();

    for(size_t idx = 0; idx < 100; idx++) {
        const Data::DataValue value = generator.initialize(rng);
        ASSERT_EQ(value.getElementType(), typeid(std::string));
        const std::string& sampled = value.getScalar<std::string>();
        ASSERT_TRUE(sampled == "first" || sampled == "second" || sampled == "third") << "The generator keeps its own copy of the list";

        const std::string cloned = clone->initialize(rng).getScalar<std::string>();
        ASSERT_TRUE(cloned == "first" || cloned == "second" || cloned == "third") << cloned;
    }

    // Any type can be sampled, here a pointer.
    const std::shared_ptr<const int> pointer = std::make_shared<const int>(42);
    EXPECT_EQ(Generators::ListUniformGenerator<std::shared_ptr<const int>>({pointer}).initialize(rng).getScalar<std::shared_ptr<const int>>(), pointer);

    EXPECT_THROW(Generators::ListUniformGenerator<int>(std::vector<int>{}).initialize(rng), std::runtime_error);
}

TEST(MultiGeneratorTest, rejectsWrongWeights)
{
    const Generators::NumericUniformGenerator<int> generator(1, 10);
    EXPECT_THROW(Generators::MultiGenerator({generator}, {1.0, 2.0}), std::runtime_error) << "One weight per generator";
    EXPECT_THROW(Generators::MultiGenerator({generator}, {-1.0}), std::runtime_error);
    EXPECT_THROW(Generators::MultiGenerator().addGenerator(generator, -1.0), std::runtime_error);

    RNG::RNG rng;
    EXPECT_THROW(Generators::MultiGenerator().initialize(rng), std::runtime_error) << "There is no generator to sample from";
}

TEST(MultiGeneratorTest, samplesTheGeneratorsWithTheirWeights)
{
    RNG::RNG rng;
    const Generators::NumericUniformGenerator<int> first(1, 5);
    Generators::MultiGenerator generator({first}, {1.0});
    generator.addGenerator(Generators::NumericUniformGenerator<int>(42, 42));
    generator.addGenerator(Generators::NumericUniformGenerator<int>(7, 7), 0.0);
    const std::unique_ptr<Generators::DataValueGenerator> clone = generator.cloneUniquePtr();

    bool firstSampled = false;
    bool secondSampled = false;
    for(size_t idx = 0; idx < 200; idx++) {
        const int value = generator.initialize(rng).getScalar<int>();
        ASSERT_NE(value, 7) << "A generator with a weight of 0 is never sampled";
        firstSampled = firstSampled || value <= 5;
        secondSampled = secondSampled || value == 42;

        ASSERT_NE(generator.mutate(Data::DataValue::scalar<int>(5), rng).getScalar<int>(), 7);
        ASSERT_NE(clone->initialize(rng).getScalar<int>(), 7) << "The clone keeps the weights";
    }
    EXPECT_TRUE(firstSampled);
    EXPECT_TRUE(secondSampled);
}

/// Representation whose individuals have a single node, holding an int in [0, 9], and answer the value of this node.
class NodeValueRepresentation : public Representations::Representation
{
  protected:
    Data::DataValue executeGenotype(const GraphBased::Genotype& genotype, const std::vector<Data::DataView>&) const override
    {
        return Data::DataValue::scalar<double>(genotype.getNodeGroup(0).getNode(0).getValue(0).getScalar<int>());
    }

    void setGenotypeConstraint() override
    {
        GraphBased::NodeConstraint nodeConstraint;
        nodeConstraint.addConstraint(Constraints::NumericRange<int>::between(0, 9));
        this->genotypeConstraint = std::make_unique<GraphBased::GenotypeConstraint>(nodeConstraint, 1, 1);
    }

  public:
    NodeValueRepresentation()
        : Representation({Dimensions::Requirement(Data::DataType::type<int>())}, Dimensions::Requirement(Data::DataType::type<double>()))
    {
        this->setGenotypeConstraint();
    }

    std::unique_ptr<Representation> cloneOnlyRepresentation() const override
    {
        return std::make_unique<NodeValueRepresentation>();
    }
};

TEST(IndividualValueGeneratorTest, initializeMutateAndClone)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();
    const Generators::IndividualValueGenerator generator(representation, std::make_shared<Mutation::PointMutator>(1.0));

    const Data::DataValue value = generator.initialize(rng);
    const std::shared_ptr<const Individual> individual = value.getScalar<std::shared_ptr<const Individual>>();
    ASSERT_NE(individual, nullptr);
    EXPECT_EQ(&individual->getRepresentation(), representation.get());
    EXPECT_TRUE(individual->isValid());

    const std::shared_ptr<const Individual> mutated = generator.mutate(value, rng).getScalar<std::shared_ptr<const Individual>>();
    ASSERT_NE(mutated, nullptr);
    EXPECT_NE(mutated, individual) << "A mutation creates a new individual, the current one is kept";
    EXPECT_EQ(&mutated->getRepresentation(), representation.get());
    EXPECT_TRUE(mutated->isValid());

    const std::shared_ptr<const Individual> cloned = generator.cloneUniquePtr()->initialize(rng).getScalar<std::shared_ptr<const Individual>>();
    EXPECT_EQ(&cloned->getRepresentation(), representation.get());
}

TEST(IndividualValueArchiveGeneratorTest, mutatedIndividualsAnswerDifferently)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();

    // On the single input of the archive, the two stored members answered 3 and 5.
    auto archive = std::make_shared<Evaluation::DataSet>(representation->getDimensionFlow().getInputDimensions(),
                                                         Dimensions::Requirement(Data::DataType::type<double>({2})));
    std::vector<Data::DataValue> inputs;
    inputs.push_back(Data::DataValue::scalar<int>(0));
    archive->addData(std::move(inputs), Data::DataValue::array1d(std::vector<double>{3.0, 5.0}));

    const Generators::IndividualValueArchiveGenerator generator(archive, representation, std::make_shared<Mutation::PointMutator>(1.0));
    const std::unique_ptr<Generators::DataValueGenerator> clone = generator.cloneUniquePtr();
    const Data::DataValue current = generator.initialize(rng);

    for(size_t idx = 0; idx < 50; idx++) {
        const std::shared_ptr<const Individual> mutated = generator.mutate(current, rng).getScalar<std::shared_ptr<const Individual>>();
        const double answer = representation->execute(mutated->getGenotype(), archive->getInputsAt(0)).getScalar<double>();
        ASSERT_TRUE(answer != 3.0 && answer != 5.0) << answer;

        const std::shared_ptr<const Individual> cloned = clone->mutate(current, rng).getScalar<std::shared_ptr<const Individual>>();
        const double clonedAnswer = representation->execute(cloned->getGenotype(), archive->getInputsAt(0)).getScalar<double>();
        ASSERT_TRUE(clonedAnswer != 3.0 && clonedAnswer != 5.0) << clonedAnswer;
    }
}

TEST(IndividualValueArchiveGeneratorTest, mutatesWhenNoDifferentAnswerIsPossible)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();
    const std::shared_ptr<const Mutation::PointMutator> mutator = std::make_shared<Mutation::PointMutator>(1.0);

    // Every possible answer (0 to 9) is in the archive: the last mutated individual is kept.
    auto fullArchive = std::make_shared<Evaluation::DataSet>(representation->getDimensionFlow().getInputDimensions(),
                                                             Dimensions::Requirement(Data::DataType::type<double>({10})));
    std::vector<Data::DataValue> inputs;
    inputs.push_back(Data::DataValue::scalar<int>(0));
    fullArchive->addData(std::move(inputs), Data::DataValue::array1d(std::vector<double>{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}));
    const Generators::IndividualValueArchiveGenerator fullGenerator(fullArchive, representation, mutator);
    const Data::DataValue current = fullGenerator.initialize(rng);
    EXPECT_TRUE(fullGenerator.mutate(current, rng).getScalar<std::shared_ptr<const Individual>>()->isValid());

    // With an empty archive, any mutated individual is different.
    auto emptyArchive = std::make_shared<Evaluation::DataSet>(representation->getDimensionFlow().getInputDimensions(),
                                                              Dimensions::Requirement(Data::DataType::type<double>({10})));
    const Generators::IndividualValueArchiveGenerator emptyGenerator(emptyArchive, representation, mutator);
    EXPECT_TRUE(emptyGenerator.mutate(current, rng).getScalar<std::shared_ptr<const Individual>>()->isValid());
}

TEST(IndividualValueGeneratorTest, mutateAnotherTypeInitializes)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();
    const Generators::IndividualValueGenerator generator(representation, std::make_shared<Mutation::PointMutator>(1.0));

    // The current value is not an individual (e.g. an index chosen by another generator of a MultiGenerator): a new individual is created.
    const Data::DataValue mutated = generator.mutate(Data::DataValue::scalar<size_t>(3), rng);
    ASSERT_TRUE(mutated.getElementType() == typeid(std::shared_ptr<const Individual>));
    const std::shared_ptr<const Individual> individual = mutated.getScalar<std::shared_ptr<const Individual>>();
    ASSERT_NE(individual, nullptr);
    EXPECT_EQ(&individual->getRepresentation(), representation.get());
    EXPECT_TRUE(individual->isValid());
}

TEST(IndividualValueArchiveGeneratorTest, mutateAnotherTypeInitializes)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();
    auto archive = std::make_shared<Evaluation::DataSet>(representation->getDimensionFlow().getInputDimensions(),
                                                         Dimensions::Requirement(Data::DataType::type<double>({1})));
    const Generators::IndividualValueArchiveGenerator generator(archive, representation, std::make_shared<Mutation::PointMutator>(1.0));

    const Data::DataValue mutated = generator.mutate(Data::DataValue::scalar<size_t>(3), rng);
    ASSERT_TRUE(mutated.getElementType() == typeid(std::shared_ptr<const Individual>));
    const std::shared_ptr<const Individual> individual = mutated.getScalar<std::shared_ptr<const Individual>>();
    ASSERT_NE(individual, nullptr);
    EXPECT_EQ(&individual->getRepresentation(), representation.get());
    EXPECT_TRUE(individual->isValid());
}

TEST(IndividualValueGeneratorTest, customGenotypeGenerator)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();
    const std::shared_ptr<const Mutation::PointMutator> mutator = std::make_shared<Mutation::PointMutator>(1.0);

    // The values are sampled in [7, 8] instead of [0, 9], the constraint of the representation.
    GraphBased::NodeGenerator nodes;
    nodes.addGenerator(Generators::NumericUniformGenerator<int>(7, 8));
    const std::shared_ptr<const GraphBased::GenotypeGenerator> genotypes
        = std::make_shared<const GraphBased::GenotypeGenerator>(nodes, std::make_pair<size_t, size_t>(1, 1));
    auto archive = std::make_shared<Evaluation::DataSet>(representation->getDimensionFlow().getInputDimensions(),
                                                         Dimensions::Requirement(Data::DataType::type<double>({1})));

    const Generators::IndividualValueGenerator generator(representation, mutator, genotypes);
    const Generators::IndividualValueArchiveGenerator archiveGenerator(archive, representation, mutator, genotypes);
    const std::unique_ptr<Generators::DataValueGenerator> clone = generator.cloneUniquePtr();
    const std::unique_ptr<Generators::DataValueGenerator> archiveClone = archiveGenerator.cloneUniquePtr();

    auto valueOf = [](const Data::DataValue& value) {
        return value.getScalar<std::shared_ptr<const Individual>>()->getGenotype().getNodeGroup(0).getNode(0).getValue(0).getScalar<int>();
    };
    const std::vector<const Generators::DataValueGenerator*> generators{&generator, &archiveGenerator, clone.get(), archiveClone.get()};
    for(const Generators::DataValueGenerator* tested: generators) {
        for(size_t idx = 0; idx < 50; idx++) {
            const Data::DataValue value = tested->initialize(rng);
            ASSERT_TRUE(valueOf(value) == 7 || valueOf(value) == 8) << valueOf(value);
            const Data::DataValue mutated = tested->mutate(value, rng);
            ASSERT_TRUE(valueOf(mutated) == 7 || valueOf(mutated) == 8) << valueOf(mutated);
        }
    }
}

TEST(MultiGeneratorTest, mutatesBetweenIndicesAndIndividuals)
{
    RNG::RNG rng;
    const std::shared_ptr<const NodeValueRepresentation> representation = std::make_shared<NodeValueRepresentation>();
    const Generators::NumericUniformGenerator<size_t> indices(0, 9);
    const Generators::IndividualValueGenerator individuals(representation, std::make_shared<Mutation::PointMutator>(1.0));
    const Generators::MultiGenerator generator({indices, individuals}, {1.0, 1.0});

    // Whatever the type of the current value, any generator can be sampled: each value type must be accepted by each generator.
    Data::DataValue value = Data::DataValue::scalar<size_t>(0);
    bool indexToIndividual = false;
    bool individualToIndex = false;
    bool individualToIndividual = false;
    for(size_t idx = 0; idx < 200; idx++) {
        const bool wasIndex = value.getElementType() == typeid(size_t);
        ASSERT_NO_THROW(value = generator.mutate(value, rng));
        const bool isIndex = value.getElementType() == typeid(size_t);
        if(isIndex) {
            ASSERT_LE(value.getScalar<size_t>(), 9u);
        } else {
            ASSERT_TRUE(value.getElementType() == typeid(std::shared_ptr<const Individual>));
            ASSERT_TRUE(value.getScalar<std::shared_ptr<const Individual>>()->isValid());
        }
        indexToIndividual = indexToIndividual || (wasIndex && !isIndex);
        individualToIndex = individualToIndex || (!wasIndex && isIndex);
        individualToIndividual = individualToIndividual || (!wasIndex && !isIndex);
    }
    EXPECT_TRUE(indexToIndividual);
    EXPECT_TRUE(individualToIndex);
    EXPECT_TRUE(individualToIndividual);
}
