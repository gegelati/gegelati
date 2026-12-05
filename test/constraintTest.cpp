#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "constraints/individualConstraint.h"
#include "constraints/multiConstraint.h"
#include "constraints/numericRange.h"
#include "constraints/unconstrainedData.h"
#include "individual.h"
#include "learn/fakeRepresentation.h"

// ============================================================================
// UnconstrainedData
// ============================================================================

TEST(UnconstrainedDataTest, acceptsEverything)
{
    const Constraints::UnconstrainedData unconstrained;
    EXPECT_TRUE(unconstrained.accepts(Data::DataValue::scalar<int>(3)));
    EXPECT_TRUE(unconstrained.accepts(Data::DataValue::array1d(std::vector<double>{-1000.0, 1000.0})));

    EXPECT_TRUE(unconstrained.isCompatibleWith(Constraints::UnconstrainedData()));
    EXPECT_FALSE(unconstrained.isCompatibleWith(Constraints::NumericRange<int>::unbounded())) << "Its values can be of any type";

    EXPECT_TRUE(unconstrained == Constraints::UnconstrainedData());
    EXPECT_TRUE(unconstrained != Constraints::NumericRange<int>::unbounded());
    EXPECT_TRUE(*unconstrained.cloneSharedPtr() == unconstrained);

    std::ostringstream printed;
    printed << unconstrained;
    EXPECT_EQ(printed.str(), "unconstrained");
    EXPECT_EQ(unconstrained.toString(), "unconstrained");

    EXPECT_THROW(unconstrained.makeGenerator(), std::runtime_error) << "A generator must be given";
}

// ============================================================================
// NumericRange
// ============================================================================

TEST(NumericRangeTest, bounds)
{
    const Constraints::NumericRange<int> between = Constraints::NumericRange<int>::between(0, 5);
    EXPECT_EQ(*between.minimum, 0);
    EXPECT_EQ(*between.maximum, 5);
    EXPECT_TRUE(between.contains(0) && between.contains(5)) << "Both bounds are included";
    EXPECT_FALSE(between.contains(-1) || between.contains(6));

    EXPECT_FALSE(Constraints::NumericRange<int>::atLeast(0).maximum.has_value());
    EXPECT_TRUE(Constraints::NumericRange<int>::atLeast(0).contains(std::numeric_limits<int>::max()));
    EXPECT_FALSE(Constraints::NumericRange<int>::atLeast(0).contains(-1));
    EXPECT_FALSE(Constraints::NumericRange<int>::atMost(0).minimum.has_value());
    EXPECT_TRUE(Constraints::NumericRange<int>::atMost(0).contains(std::numeric_limits<int>::lowest()));
    EXPECT_FALSE(Constraints::NumericRange<int>::atMost(0).contains(1));
    EXPECT_TRUE(Constraints::NumericRange<double>::unbounded().contains(-1e300));

    // The bounds keep their exact type.
    const uint64_t maximum = std::numeric_limits<uint64_t>::max();
    EXPECT_TRUE(Constraints::NumericRange<uint64_t>::between(maximum - 1, maximum).contains(maximum));
    EXPECT_FALSE(Constraints::NumericRange<uint64_t>::between(maximum - 1, maximum).contains(maximum - 2));

    EXPECT_THROW(Constraints::NumericRange<int>::between(2, 1), std::invalid_argument);
}

TEST(NumericRangeTest, acceptsEveryElement)
{
    const Constraints::NumericRange<int> range = Constraints::NumericRange<int>::between(0, 9);
    EXPECT_TRUE(range.accepts(Data::DataValue::scalar<int>(9)));
    EXPECT_FALSE(range.accepts(Data::DataValue::scalar<int>(10)));
    EXPECT_FALSE(range.accepts(Data::DataValue::scalar<double>(1.0))) << "The elements must be of the type of the range";

    EXPECT_TRUE(range.accepts(Data::DataValue::array2d(std::vector<std::vector<int>>{{0, 5}, {1, 9}})));
    EXPECT_FALSE(range.accepts(Data::DataValue::array2d(std::vector<std::vector<int>>{{0, 5}, {1, 10}})));

    // Only the elements of a view are checked.
    const Data::DataValue matrix = Data::DataValue::array2d(std::vector<std::vector<int>>{
        {10, 10, 10, 10},
        {10, 1, 2, 3},
        {10, 4, 5, 6},
        {10, 7, 8, 9}});
    EXPECT_FALSE(range.accepts(matrix));
    EXPECT_TRUE(range.accepts(matrix.view().getSubView(Data::DataType::type<int>({3, 3}), 5)));
}

TEST(NumericRangeTest, isCompatibleWith)
{
    const Constraints::NumericRange<double> range = Constraints::NumericRange<double>::between(-0.5, 0.5);

    // Each value of the producer must be accepted by the consumer.
    EXPECT_TRUE(range.isCompatibleWith(Constraints::NumericRange<double>::between(-1.0, 1.0)));
    EXPECT_TRUE(range.isCompatibleWith(range));
    EXPECT_FALSE(range.isCompatibleWith(Constraints::NumericRange<double>::between(-0.25, 0.25)));
    EXPECT_TRUE(range.isCompatibleWith(Constraints::NumericRange<double>::atLeast(-1.0)));
    EXPECT_TRUE(range.isCompatibleWith(Constraints::NumericRange<double>::unbounded()));
    EXPECT_FALSE(Constraints::NumericRange<double>::atLeast(0.0).isCompatibleWith(Constraints::NumericRange<double>::between(0.0, 1.0)));
    EXPECT_FALSE(Constraints::NumericRange<double>::atMost(0.0).isCompatibleWith(Constraints::NumericRange<double>::between(-1.0, 0.0)));

    EXPECT_TRUE(range.isCompatibleWith(Constraints::UnconstrainedData()));
    EXPECT_FALSE(range.isCompatibleWith(Constraints::NumericRange<float>::unbounded())) << "The types must be the same";
}

TEST(NumericRangeTest, equalsCloneAndPrint)
{
    const Constraints::NumericRange<double> range = Constraints::NumericRange<double>::between(-0.4, 0.4);
    EXPECT_TRUE(range == Constraints::NumericRange<double>::between(-0.4, 0.4));
    EXPECT_TRUE(range != Constraints::NumericRange<double>::between(-0.4, 0.5));
    EXPECT_TRUE(range != Constraints::NumericRange<float>::between(-0.4f, 0.4f));
    EXPECT_TRUE(range != Constraints::UnconstrainedData());
    EXPECT_TRUE(*range.cloneSharedPtr() == range);

    EXPECT_EQ(range.toString(), "Numeric Range: [-0.4, 0.4] of type: double");
    EXPECT_EQ(Constraints::NumericRange<int>::unbounded().toString(), "Numeric Range: [-inf, +inf] of type: int");
}

TEST(NumericRangeTest, makeGenerator)
{
    RNG::RNG rng;

    // A range gives values inside it.
    const std::unique_ptr<Generators::DataValueGenerator> between = Constraints::NumericRange<size_t>::between(3, 5).makeGenerator();
    for(size_t idx = 0; idx < 100; idx++) {
        const size_t value = between->initialize(rng).getScalar<size_t>();
        ASSERT_TRUE(value >= 3 && value <= 5) << value;
    }

    // A missing bound takes the other one, or 0.
    EXPECT_EQ(Constraints::NumericRange<double>::unbounded().makeGenerator()->initialize(rng).getScalar<double>(), 0.0);
    EXPECT_EQ(Constraints::NumericRange<int>::atLeast(5).makeGenerator()->initialize(rng).getScalar<int>(), 5);
    EXPECT_EQ(Constraints::NumericRange<int>::atMost(-2).makeGenerator()->initialize(rng).getScalar<int>(), -2);
}

TEST(NumericRangeTest, makeGeneratorWarnsOnceForAMissingBound)
{
    // A type used by no other test, since the warning is written once per type.
    testing::internal::CaptureStderr();
    Constraints::NumericRange<short>::atLeast(2).makeGenerator();
    Constraints::NumericRange<short>::unbounded().makeGenerator();
    const std::string warnings = testing::internal::GetCapturedStderr();
    EXPECT_NE(warnings.find("missing bound"), std::string::npos) << warnings;
    EXPECT_EQ(warnings.find("missing bound"), warnings.rfind("missing bound")) << "Only one warning: " << warnings;

    testing::internal::CaptureStderr();
    Constraints::NumericRange<short>::between(1, 2).makeGenerator();
    EXPECT_TRUE(testing::internal::GetCapturedStderr().empty()) << "No warning when both bounds are given";
}

// ============================================================================
// MultiConstraint
// ============================================================================

TEST(MultiConstraintTest, accepts)
{
    // An int in [0, 2], or a double in [10, 20].
    const Constraints::MultiConstraint numbers({Constraints::NumericRange<int>::between(0, 2).cloneSharedPtr(),
                                               Constraints::NumericRange<double>::between(10.0, 20.0).cloneSharedPtr()});
    EXPECT_TRUE(numbers.accepts(Data::DataValue::scalar<int>(1)));
    EXPECT_TRUE(numbers.accepts(Data::DataValue::scalar<double>(15.0)));
    EXPECT_FALSE(numbers.accepts(Data::DataValue::scalar<int>(15))) << "Each value is checked by the constraint of its type";
    EXPECT_FALSE(numbers.accepts(Data::DataValue::scalar<double>(1.0)));

    EXPECT_THROW(Constraints::MultiConstraint(std::vector<std::shared_ptr<const Constraints::Constraint>>{}), std::invalid_argument);
}

TEST(MultiConstraintTest, isCompatibleWith)
{
    // An int in [0, 2] or in [5, 6].
    const Constraints::MultiConstraint ints({Constraints::NumericRange<int>::between(0, 2).cloneSharedPtr(),
                                            Constraints::NumericRange<int>::between(5, 6).cloneSharedPtr()});

    // As a producer: each of its constraints must be compatible with the consumer.
    EXPECT_TRUE(ints.isCompatibleWith(Constraints::NumericRange<int>::between(0, 10)));
    EXPECT_FALSE(ints.isCompatibleWith(Constraints::NumericRange<int>::between(0, 2)));
    EXPECT_TRUE(ints.isCompatibleWith(Constraints::UnconstrainedData()));

    // As a consumer: only a MultiConstraint is compatible with it.
    EXPECT_FALSE(Constraints::NumericRange<int>::between(0, 1).isCompatibleWith(ints));

    // Between two MultiConstraint: each constraint of the producer is compatible with one of the consumer.
    EXPECT_TRUE(ints.isCompatibleWith(Constraints::MultiConstraint({Constraints::NumericRange<int>::between(0, 2).cloneSharedPtr(),
                                                                   Constraints::NumericRange<int>::between(5, 8).cloneSharedPtr()})));
    EXPECT_FALSE(ints.isCompatibleWith(Constraints::MultiConstraint({Constraints::NumericRange<int>::between(0, 2).cloneSharedPtr(),
                                                                    Constraints::NumericRange<int>::between(7, 8).cloneSharedPtr()})));
}

TEST(MultiConstraintTest, equalsCloneAndPrint)
{
    const std::shared_ptr<const Constraints::Constraint> low = Constraints::NumericRange<int>::between(0, 2).cloneSharedPtr();
    const std::shared_ptr<const Constraints::Constraint> high = Constraints::NumericRange<int>::between(5, 6).cloneSharedPtr();
    const Constraints::MultiConstraint ints({low, high});

    EXPECT_TRUE(ints == Constraints::MultiConstraint({Constraints::NumericRange<int>::between(0, 2).cloneSharedPtr(), high}));
    EXPECT_TRUE(ints != Constraints::MultiConstraint({high, low})) << "The order of the constraints matters";
    EXPECT_TRUE(ints != Constraints::MultiConstraint({low}));
    EXPECT_TRUE(ints != *low);
    EXPECT_TRUE(*ints.cloneSharedPtr() == ints);

    EXPECT_EQ(ints.toString(), "one of (" + low->toString() + ", " + high->toString() + ")");
    EXPECT_THROW(ints.makeGenerator(), std::runtime_error) << "A generator must be given";
}

// ============================================================================
// IndividualConstraint
// ============================================================================

class IndividualConstraintTest : public ::testing::Test
{
  protected:
    const Dimensions::Requirement input{Data::DataType::type<double>({4})};
    const Dimensions::Requirement otherInput{Data::DataType::type<double>({8})};
    const Constraints::NumericRange<size_t> actions = Constraints::NumericRange<size_t>::between(0, 2);

    // Accepts the individuals using an array of 4 doubles, and returning an action.
    const Constraints::IndividualConstraint constraint{{this->input}, this->actions};

    // A valid individual, using the given input and returning a size_t in the given constraint.
    Data::DataValue makeIndividual(const Dimensions::Requirement& individualInput, const Constraints::Constraint& output) const
    {
        auto representation = std::make_shared<Representations::FakeRepresentation>(std::vector<Dimensions::Requirement>{individualInput},
                                                                                     Dimensions::Requirement(Data::DataType::type<size_t>(), output));
        auto genotype = std::make_unique<GraphBased::Genotype>();
        auto group = std::make_unique<GraphBased::NodeGroup>();
        group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<double>{1.0}));
        genotype->addNodeGroup(std::move(group));
        std::shared_ptr<const Individual> individual = std::make_shared<Individual>(representation, std::move(genotype));
        return Data::DataValue::scalar<std::shared_ptr<const Individual>>(individual);
    }
};

TEST_F(IndividualConstraintTest, accepts)
{
    EXPECT_TRUE(this->constraint.accepts(this->makeIndividual(this->input, this->actions)));
    EXPECT_TRUE(this->constraint.accepts(this->makeIndividual(this->input, Constraints::NumericRange<size_t>::between(1, 2))))
        << "An individual whose outputs stay in the range is accepted";
    EXPECT_FALSE(this->constraint.accepts(this->makeIndividual(this->input, Constraints::NumericRange<size_t>::between(0, 5))))
        << "An individual whose outputs can leave the range is refused";
    EXPECT_FALSE(this->constraint.accepts(this->makeIndividual(this->otherInput, this->actions))) << "The individual must use the inputs";

    EXPECT_FALSE(this->constraint.accepts(Data::DataValue::scalar<size_t>(1))) << "A number is not an individual";
    EXPECT_FALSE(this->constraint.accepts(Data::DataValue::scalar<std::shared_ptr<const Individual>>(nullptr)));

    // An individual without genotype is not valid.
    auto representation = std::make_shared<Representations::FakeRepresentation>(std::vector<Dimensions::Requirement>{this->input},
                                                                                Dimensions::Requirement(Data::DataType::type<size_t>(), this->actions));
    std::shared_ptr<const Individual> invalid = std::make_shared<Individual>(representation);
    EXPECT_FALSE(this->constraint.accepts(Data::DataValue::scalar<std::shared_ptr<const Individual>>(invalid)));
}

TEST_F(IndividualConstraintTest, isCompatibleWith)
{
    EXPECT_TRUE(this->constraint.isCompatibleWith(Constraints::UnconstrainedData()));
    EXPECT_TRUE(this->constraint.isCompatibleWith(Constraints::IndividualConstraint({this->input}, Constraints::NumericRange<size_t>::between(0, 5))))
        << "Its individuals return outputs in the wider range of the consumer";
    EXPECT_FALSE(this->constraint.isCompatibleWith(Constraints::IndividualConstraint({this->input}, Constraints::NumericRange<size_t>::between(1, 2))));
    EXPECT_FALSE(this->constraint.isCompatibleWith(Constraints::IndividualConstraint({this->otherInput}, this->actions)));

    EXPECT_FALSE(this->constraint.isCompatibleWith(this->actions)) << "An individual is not a number";
    EXPECT_FALSE(this->actions.isCompatibleWith(this->constraint));
}

TEST_F(IndividualConstraintTest, equalsCloneAndPrint)
{
    EXPECT_TRUE(this->constraint == Constraints::IndividualConstraint({this->input}, this->actions));
    EXPECT_TRUE(this->constraint != Constraints::IndividualConstraint({this->input}, Constraints::NumericRange<size_t>::between(0, 5)));
    EXPECT_TRUE(this->constraint != Constraints::IndividualConstraint({this->otherInput}, this->actions));
    EXPECT_TRUE(this->constraint != this->actions);
    EXPECT_TRUE(*this->constraint.cloneSharedPtr() == this->constraint);

    EXPECT_EQ(this->constraint.toString(), "individual with inputs (" + this->input.summary() + ") and output in " + this->actions.toString());
    EXPECT_THROW(this->constraint.makeGenerator(), std::runtime_error) << "The individuals must come from a given generator";

    // For coverage
    EXPECT_NO_THROW(Constraints::IndividualConstraint({this->input, this->otherInput}, this->actions).toString());
}