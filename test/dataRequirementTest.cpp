#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <vector>

#include "constraints/numericRange.h"
#include "data/dataValue.h"
#include "dimensions/requirement.h"

TEST(DataRequirementTest, acceptsTheShapeTypeAndConstraint)
{
    // Without constraint, only the shape and the type are checked.
    const Dimensions::Requirement unconstrained(Data::DataType::type<int>({3}));
    EXPECT_EQ(unconstrained.getDataType(), Data::DataType::type<int>({3}));
    EXPECT_TRUE(unconstrained.getConstraint() == Constraints::UnconstrainedData());
    EXPECT_TRUE(unconstrained.accepts(Data::DataValue::array1d(std::vector<int>{1, 2, 3}).view()));
    EXPECT_FALSE(unconstrained.accepts(Data::DataValue::array1d(std::vector<int>{1, 2}).view()));
    EXPECT_FALSE(unconstrained.accepts(Data::DataValue::array1d(std::vector<double>{1.0, 2.0, 3.0}).view()));

    // With a constraint, every element is checked too.
    const Dimensions::Requirement range(Data::DataType::type<double>({3}), Constraints::NumericRange<double>::between(-0.4, 0.4));
    EXPECT_TRUE(range.accepts(Data::DataValue::array1d(std::vector<double>{-0.4, 0.0, 0.4}).view()));
    EXPECT_FALSE(range.accepts(Data::DataValue::array1d(std::vector<double>{-0.4, 0.5, 0.4}).view()));

    // A constraint of another type than the data refuses everything.
    const Dimensions::Requirement mismatched(Data::DataType::type<int>(), Constraints::NumericRange<double>::between(0.0, 1.0));
    EXPECT_FALSE(mismatched.accepts(Data::DataValue::scalar(1).view()));
}

TEST(DataRequirementTest, constructorsCopyOrShareTheConstraint)
{
    const Constraints::NumericRange<int> constraint = Constraints::NumericRange<int>::between(0, 5);
    const Dimensions::Requirement copied(Data::DataType::type<int>(), constraint);
    EXPECT_NE(&copied.getConstraint(), &constraint);
    EXPECT_TRUE(copied.getConstraint() == constraint);

    const std::shared_ptr<const Constraints::Constraint> shared = constraint.cloneSharedPtr();
    const Dimensions::Requirement sharing(Data::DataType::type<int>(), shared);
    EXPECT_EQ(&sharing.getConstraint(), shared.get());

    const Dimensions::Requirement empty;
    EXPECT_TRUE(empty.getConstraint() == Constraints::UnconstrainedData());
}

TEST(DataRequirementTest, isCompatibleWith)
{
    const Dimensions::Requirement producer(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-0.5, 0.5));
    EXPECT_TRUE(producer.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-1.0, 1.0))));
    EXPECT_FALSE(producer.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-0.25, 0.25))));
    EXPECT_TRUE(producer.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>())));
    EXPECT_FALSE(producer.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<float>()))) << "The types must be the same";
    EXPECT_FALSE(producer.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>({2})))) << "The shapes must be the same";

    EXPECT_FALSE(Dimensions::Requirement(Data::DataType::type<double>()).isCompatibleWith(producer))
        << "An unconstrained value can leave the range of the consumer";
}

TEST(DataRequirementTest, equality)
{
    const Dimensions::Requirement range(Data::DataType::type<int>(), Constraints::NumericRange<int>::between(0, 5));
    EXPECT_TRUE(range == Dimensions::Requirement(Data::DataType::type<int>(), Constraints::NumericRange<int>::between(0, 5)));
    EXPECT_FALSE(range != Dimensions::Requirement(Data::DataType::type<int>(), Constraints::NumericRange<int>::between(0, 5)));
    EXPECT_TRUE(range != Dimensions::Requirement(Data::DataType::type<int>(), Constraints::NumericRange<int>::between(0, 6)));
    EXPECT_TRUE(range != Dimensions::Requirement(Data::DataType::type<int>()));
    EXPECT_TRUE(range != Dimensions::Requirement(Data::DataType::type<int>({1}), Constraints::NumericRange<int>::between(0, 5)));
}

TEST(DataRequirementTest, toStringAndSummary)
{
    const Dimensions::Requirement unconstrained(Data::DataType::type<int>({3}));
    const Dimensions::Requirement numeric(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-0.4, 0.4));

    EXPECT_EQ(unconstrained.toString(), "Requirement{\n\tDataType{rank=1, dimensions=[3], strides=[1], elementType=int, elementSize=4},\n\tRequirement: unconstrained\n}");
    EXPECT_EQ(numeric.toString(), "Requirement{\n\tDataType{rank=0, dimensions=[], strides=[], elementType=double, elementSize=8},\n\tRequirement: Numeric Range: [-0.4, 0.4] of type: double\n}");
    EXPECT_EQ(numeric.summary(), Data::DataType::type<double>().summary() + " in Numeric Range: [-0.4, 0.4] of type: double");

    std::ostringstream printed;
    printed << numeric;
    EXPECT_EQ(printed.str(), numeric.toString());
}

TEST(DataRequirementTest, acceptListValuesAndViews)
{
    const std::vector<Dimensions::Requirement> requirements{Dimensions::Requirement(Data::DataType::type<int>()),
                                                            Dimensions::Requirement(Data::DataType::type<double>({2}))};
    std::vector<Data::DataValue> values;
    values.push_back(Data::DataValue::scalar<int>(1));
    values.push_back(Data::DataValue::array1d(std::vector<double>{1.0, 2.0}));
    EXPECT_TRUE(Dimensions::Requirement::acceptListValues(requirements, values));
    EXPECT_TRUE(Dimensions::Requirement::acceptListViews(requirements, {values[0].view(), values[1].view()}));

    EXPECT_FALSE(Dimensions::Requirement::acceptListViews(requirements, {values[1].view(), values[0].view()})) << "Each value is checked by the requirement at its position";
    EXPECT_FALSE(Dimensions::Requirement::acceptListViews(requirements, {values[0].view()})) << "There must be one value per requirement";
}
