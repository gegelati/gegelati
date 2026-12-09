#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "activationFunctions/argMax.h"
#include "activationFunctions/replaceNaN.h"
#include "activationFunctions/sigmoid.h"
#include "activationFunctions/sum.h"
#include "activationFunctions/tanh.h"
#include "constraints/numericRange.h"
#include "data/dataValue.h"
#include "dimensions/requirement.h"

// ============================================================================
// Tanh
// ============================================================================

TEST(TanhTest, nameAndRequirements)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({3}));
    const ActivationFunctions::Tanh<double> tanh(input);

    EXPECT_EQ(tanh.name(), "TanH");
    ASSERT_EQ(tanh.inputDimensions().size(), 1u);
    EXPECT_EQ(tanh.inputDimensions()[0], input);
    EXPECT_EQ(tanh.outputDimension(), Dimensions::Requirement(Data::DataType::type<double>({3}), Constraints::NumericRange<double>::between(-1.0, 1.0)))
        << "The shape is kept, and each element is in [-1, 1]";
}

TEST(TanhTest, execute)
{
    const ActivationFunctions::Tanh<double> tanh{Dimensions::Requirement(Data::DataType::type<double>())};
    for(double x: {-2.0, -0.5, 0.0, 0.5, 2.0}) {
        const Data::DataValue result = tanh.execute(Data::DataValue::scalar(x));
        ASSERT_EQ(result.getRank(), 0u);
        EXPECT_NEAR(result.getScalar<double>(), std::tanh(x), 1e-6);
    }
    EXPECT_NEAR(tanh.execute(Data::DataValue::scalar(1000.0)).getScalar<double>(), 1.0, 1e-6);
    EXPECT_NEAR(tanh.execute(Data::DataValue::scalar(-1000.0)).getScalar<double>(), -1.0, 1e-6);

    // Each element of an array is transformed, and the shape is kept.
    const ActivationFunctions::Tanh<double> tanh2d(Dimensions::Requirement(Data::DataType::type<double>({2, 3})));
    const std::vector<double> source{-100.0, -0.5, 0.0, 0.5, 1.0, 100.0};
    const Data::DataValue result = tanh2d.execute(Data::DataValue::array(source, {2, 3}));
    EXPECT_EQ(result.getType(), Data::DataType::type<double>({2, 3}));
    for(size_t i = 0; i < source.size(); i++) {
        EXPECT_NEAR(result.getData<double>()[i], std::tanh(source[i]), 1e-6);
    }
    EXPECT_TRUE(tanh2d.outputDimension().accepts(result.view()));

    // Float values stay floats.
    const ActivationFunctions::Tanh<float> tanhFloat{Dimensions::Requirement(Data::DataType::type<float>())};
    const Data::DataValue floatResult = tanhFloat.execute(Data::DataValue::scalar(0.75f));
    EXPECT_EQ(floatResult.getElementType(), typeid(float));
    EXPECT_NEAR(floatResult.getScalar<float>(), std::tanh(0.75f), 1e-6f);
}

TEST(TanhTest, clone)
{
    const ActivationFunctions::Tanh<double> tanh(Dimensions::Requirement(Data::DataType::type<double>({2})));
    const std::unique_ptr<ActivationFunctions::ActivationFunction> clone = tanh.cloneUniquePtr();

    EXPECT_EQ(clone->name(), "TanH");
    EXPECT_EQ(clone->inputDimensions(), tanh.inputDimensions());
    EXPECT_EQ(clone->outputDimension(), tanh.outputDimension());
    EXPECT_EQ(clone->execute(Data::DataValue::array1d(std::vector<double>{0.5, -2.0})),
              tanh.execute(Data::DataValue::array1d(std::vector<double>{0.5, -2.0})));
}

// ============================================================================
// ReplaceNaN
// ============================================================================

TEST(ReplaceNaNTest, nameAndRequirements)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({3}), Constraints::NumericRange<double>::between(-1.0, 1.0));
    const ActivationFunctions::ReplaceNaN<double> replaceNaN(input, 0.0);

    EXPECT_EQ(replaceNaN.name(), "ReplaceNaN");
    ASSERT_EQ(replaceNaN.inputDimensions().size(), 1u);
    EXPECT_EQ(replaceNaN.inputDimensions()[0], input);
    EXPECT_EQ(replaceNaN.outputDimension(), input) << "The output has the requirement of the input";
}

TEST(ReplaceNaNTest, execute)
{
    const ActivationFunctions::ReplaceNaN<double> replaceNaN(Dimensions::Requirement(Data::DataType::type<double>({2, 2})), 0.5);
    const Data::DataValue result = replaceNaN.execute(Data::DataValue::array(std::vector<double>{std::nan(""), -2.0, 3.0, std::nan("")}, {2, 2}));
    EXPECT_EQ(result.getType(), Data::DataType::type<double>({2, 2}));
    EXPECT_EQ(std::vector<double>(result.getData<double>().get(), result.getData<double>().get() + 4), (std::vector<double>{0.5, -2.0, 3.0, 0.5}))
        << "Only the NaN elements are replaced";

    // Float values stay floats.
    const ActivationFunctions::ReplaceNaN<float> replaceNaNFloat(Dimensions::Requirement(Data::DataType::type<float>()), 1.0f);
    const Data::DataValue floatResult = replaceNaNFloat.execute(Data::DataValue::scalar(std::nanf("")));
    EXPECT_EQ(floatResult.getElementType(), typeid(float));
    EXPECT_EQ(floatResult.getScalar<float>(), 1.0f);
}

TEST(ReplaceNaNTest, beforeTanh)
{
    // A NaN register becomes the replacement, then the tanh gives an action in [-1, 1].
    const Dimensions::Requirement input(Data::DataType::type<double>({2}));
    const ActivationFunctions::ReplaceNaN<double> replaceNaN(input, 0.0);
    const ActivationFunctions::Tanh<double> tanh(replaceNaN.outputDimension());
    const Data::DataValue result = tanh.execute(replaceNaN.execute(Data::DataValue::array1d(std::vector<double>{std::nan(""), 0.5})));
    EXPECT_EQ(result.getData<double>()[0], 0.0);
    EXPECT_NEAR(result.getData<double>()[1], std::tanh(0.5), 1e-9);
    EXPECT_TRUE(tanh.outputDimension().accepts(result.view()));
}

TEST(ReplaceNaNTest, clone)
{
    const ActivationFunctions::ReplaceNaN<double> replaceNaN(Dimensions::Requirement(Data::DataType::type<double>({2})), -1.0);
    const std::unique_ptr<ActivationFunctions::ActivationFunction> clone = replaceNaN.cloneUniquePtr();

    EXPECT_EQ(clone->name(), "ReplaceNaN");
    EXPECT_EQ(clone->outputDimension(), replaceNaN.outputDimension());
    EXPECT_EQ(clone->execute(Data::DataValue::array1d(std::vector<double>{std::nan(""), 2.0})),
              replaceNaN.execute(Data::DataValue::array1d(std::vector<double>{std::nan(""), 2.0})));
}

// ============================================================================
// Sigmoid
// ============================================================================

TEST(SigmoidTest, nameAndRequirements)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({3}));
    const ActivationFunctions::Sigmoid<double> sigmoid(input);

    EXPECT_EQ(sigmoid.name(), "Sigmoid");
    ASSERT_EQ(sigmoid.inputDimensions().size(), 1u);
    EXPECT_EQ(sigmoid.inputDimensions()[0], input);
    EXPECT_EQ(sigmoid.outputDimension(), Dimensions::Requirement(Data::DataType::type<double>({3}), Constraints::NumericRange<double>::between(0.0, 1.0)))
        << "The shape is kept, and each element is in [0, 1]";
}

TEST(SigmoidTest, execute)
{
    const ActivationFunctions::Sigmoid<double> sigmoid{Dimensions::Requirement(Data::DataType::type<double>())};
    EXPECT_DOUBLE_EQ(sigmoid.execute(Data::DataValue::scalar(0.0)).getScalar<double>(), 0.5);
    for(double x: {-3.0, -0.5, 0.5, 2.0}) {
        const Data::DataValue result = sigmoid.execute(Data::DataValue::scalar(x));
        ASSERT_EQ(result.getRank(), 0u);
        EXPECT_NEAR(result.getScalar<double>(), 1.0 / (1.0 + std::exp(-x)), 1e-6);
    }

    // Large values do not overflow.
    const double high = sigmoid.execute(Data::DataValue::scalar(1000.0)).getScalar<double>();
    const double low = sigmoid.execute(Data::DataValue::scalar(-1000.0)).getScalar<double>();
    EXPECT_NEAR(high, 1.0, 1e-6);
    EXPECT_NEAR(low, 0.0, 1e-6);
    EXPECT_TRUE(sigmoid.outputDimension().accepts(Data::DataValue::scalar(high).view()));
    EXPECT_TRUE(sigmoid.outputDimension().accepts(Data::DataValue::scalar(low).view()));

    // Each element of an array is transformed, and the shape is kept.
    const ActivationFunctions::Sigmoid<double> sigmoid2d(Dimensions::Requirement(Data::DataType::type<double>({2, 2})));
    const std::vector<double> source{-1.0, 0.0, 1.0, 3.0};
    const Data::DataValue result = sigmoid2d.execute(Data::DataValue::array(source, {2, 2}));
    EXPECT_EQ(result.getType(), Data::DataType::type<double>({2, 2}));
    for(size_t i = 0; i < source.size(); i++) {
        EXPECT_NEAR(result.getData<double>()[i], 1.0 / (1.0 + std::exp(-source[i])), 1e-6);
    }

    // Float values stay floats.
    const ActivationFunctions::Sigmoid<float> sigmoidFloat(Dimensions::Requirement(Data::DataType::type<float>({3})));
    const Data::DataValue floatResult = sigmoidFloat.execute(Data::DataValue::array1d(std::vector<float>{-1.0f, 0.0f, 1.0f}));
    EXPECT_EQ(floatResult.getElementType(), typeid(float));
    EXPECT_NEAR(floatResult.getData<float>()[1], 0.5f, 1e-6f);
}

TEST(SigmoidTest, clone)
{
    const ActivationFunctions::Sigmoid<double> sigmoid(Dimensions::Requirement(Data::DataType::type<double>({2})));
    const std::unique_ptr<ActivationFunctions::ActivationFunction> clone = sigmoid.cloneUniquePtr();

    EXPECT_EQ(clone->name(), "Sigmoid");
    EXPECT_EQ(clone->inputDimensions(), sigmoid.inputDimensions());
    EXPECT_EQ(clone->outputDimension(), sigmoid.outputDimension());
    EXPECT_EQ(clone->execute(Data::DataValue::array1d(std::vector<double>{0.5, -2.0})),
              sigmoid.execute(Data::DataValue::array1d(std::vector<double>{0.5, -2.0})));
}

// ============================================================================
// ArgMax
// ============================================================================

TEST(ArgMaxTest, nameAndRequirements)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({4}));
    const ActivationFunctions::ArgMax<double> argmax(input);

    EXPECT_EQ(argmax.name(), "ArgMax");
    ASSERT_EQ(argmax.inputDimensions().size(), 1u);
    EXPECT_EQ(argmax.inputDimensions()[0], input);
    EXPECT_EQ(argmax.outputDimension(), Dimensions::Requirement(Data::DataType::type<size_t>(), Constraints::NumericRange<size_t>::between(0, 3)))
        << "The output is the index of one of the 4 elements";
}

TEST(ArgMaxTest, execute)
{
    const ActivationFunctions::ArgMax<int> argmax(Dimensions::Requirement(Data::DataType::type<int>({5})));
    const Data::DataValue result = argmax.execute(Data::DataValue::array1d(std::vector<int>{1, 5, 2, 9, 3}));
    EXPECT_EQ(result.getType(), Data::DataType::type<size_t>());
    EXPECT_EQ(result.getScalar<size_t>(), 3u);
    EXPECT_TRUE(argmax.outputDimension().accepts(result.view()));

    EXPECT_EQ(argmax.execute(Data::DataValue::array1d(std::vector<int>{10, 5, 3, 1, 0})).getScalar<size_t>(), 0u) << "The first element";
    EXPECT_EQ(argmax.execute(Data::DataValue::array1d(std::vector<int>{1, 2, 3, 4, 10})).getScalar<size_t>(), 4u) << "The last element";
    EXPECT_EQ(argmax.execute(Data::DataValue::array1d(std::vector<int>{5, 9, 9, 2, 9})).getScalar<size_t>(), 1u) << "The first of the maximums";
    EXPECT_EQ(argmax.execute(Data::DataValue::array1d(std::vector<int>{7, 7, 7, 7, 7})).getScalar<size_t>(), 0u);
    EXPECT_EQ(argmax.execute(Data::DataValue::array1d(std::vector<int>{-10, -3, -7, -5, -4})).getScalar<size_t>(), 1u);

    // Other numeric types.
    EXPECT_EQ(ActivationFunctions::ArgMax<double>(Dimensions::Requirement(Data::DataType::type<double>({4})))
                  .execute(Data::DataValue::array1d(std::vector<double>{0.1, 0.9, 0.3, 0.7})).getScalar<size_t>(), 1u);
    EXPECT_EQ(ActivationFunctions::ArgMax<float>(Dimensions::Requirement(Data::DataType::type<float>({4})))
                  .execute(Data::DataValue::array1d(std::vector<float>{0.1f, 0.3f, 0.9f, 0.7f})).getScalar<size_t>(), 2u);
    EXPECT_EQ(ActivationFunctions::ArgMax<uint32_t>(Dimensions::Requirement(Data::DataType::type<uint32_t>({4})))
                  .execute(Data::DataValue::array1d(std::vector<uint32_t>{1u, 50u, 25u, 100u})).getScalar<size_t>(), 3u);

    // The index of an element of a 2D array is its position in memory.
    const ActivationFunctions::ArgMax<int> argmax2d(Dimensions::Requirement(Data::DataType::type<int>({2, 3})));
    EXPECT_EQ(argmax2d.execute(Data::DataValue::array2d(std::vector<std::vector<int>>{{1, 2, 3}, {4, 10, 6}})).getScalar<size_t>(), 4u);
    EXPECT_EQ(argmax2d.outputDimension(), Dimensions::Requirement(Data::DataType::type<size_t>(), Constraints::NumericRange<size_t>::between(0, 5)));
}

TEST(ArgMaxTest, clone)
{
    const ActivationFunctions::ArgMax<double> argmax(Dimensions::Requirement(Data::DataType::type<double>({4})));
    const std::unique_ptr<ActivationFunctions::ActivationFunction> clone = argmax.cloneUniquePtr();

    EXPECT_EQ(clone->name(), "ArgMax");
    EXPECT_EQ(clone->inputDimensions(), argmax.inputDimensions());
    EXPECT_EQ(clone->outputDimension(), argmax.outputDimension());
    EXPECT_EQ(clone->execute(Data::DataValue::array1d(std::vector<double>{1.0, 5.0, 2.0, 3.0})).getScalar<size_t>(), 1u);
}

// ============================================================================
// Sum
// ============================================================================

TEST(SumTest, nameAndRequirements)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({8, 28, 28}));
    const ActivationFunctions::Sum<double> sum(input, {1, 2});

    EXPECT_EQ(sum.name(), "Sum");
    ASSERT_EQ(sum.inputDimensions().size(), 1u);
    EXPECT_EQ(sum.inputDimensions()[0], input);
    EXPECT_EQ(sum.outputDimension(), Dimensions::Requirement(Data::DataType::type<double>({8}), Constraints::NumericRange<double>::unbounded()))
        << "The reduced axes are removed";
    EXPECT_EQ(ActivationFunctions::Sum<double>(input).outputDimension().getDataType(), Data::DataType::type<double>())
        << "Without axis, all the elements are added";

    // The axes must exist, and be given once.
    EXPECT_THROW(ActivationFunctions::Sum<double>(input, {3}), std::invalid_argument);
    EXPECT_THROW(ActivationFunctions::Sum<double>(input, {1, 1}), std::invalid_argument);
    EXPECT_THROW(ActivationFunctions::Sum<int>{input}, std::invalid_argument) << "The elements must be of type T";
}

TEST(SumTest, execute)
{
    const Dimensions::Requirement input(Data::DataType::type<int>({2, 3}));
    const Data::DataValue matrix = Data::DataValue::array2d(std::vector<std::vector<int>>{{1, 2, 3}, {4, 5, 6}});

    EXPECT_EQ(ActivationFunctions::Sum<int>(input).execute(matrix), Data::DataValue::scalar<int>(21));
    EXPECT_EQ(ActivationFunctions::Sum<int>(input, {0, 1}).execute(matrix), Data::DataValue::scalar<int>(21));
    EXPECT_EQ(ActivationFunctions::Sum<int>(input, {0}).execute(matrix), Data::DataValue::array1d(std::vector<int>{5, 7, 9}));
    EXPECT_EQ(ActivationFunctions::Sum<int>(input, {1}).execute(matrix), Data::DataValue::array1d(std::vector<int>{6, 15}));
    EXPECT_EQ(ActivationFunctions::Sum<int>(Dimensions::Requirement(Data::DataType::type<int>({4})))
                  .execute(Data::DataValue::array1d(std::vector<int>{-2, 5, -1, 3})), Data::DataValue::scalar<int>(5));

    // The last axis of a 3D array.
    const ActivationFunctions::Sum<int> sum3d(Dimensions::Requirement(Data::DataType::type<int>({2, 2, 3})), {2});
    const Data::DataValue result = sum3d.execute(Data::DataValue::array(std::vector<int>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}, {2, 2, 3}));
    EXPECT_EQ(result, Data::DataValue::array(std::vector<int>{6, 15, 24, 33}, {2, 2}));
    EXPECT_TRUE(sum3d.outputDimension().accepts(result.view()));

    EXPECT_THROW(ActivationFunctions::Sum<int>(input).execute(Data::DataValue::zeros<double>({2, 3})), std::invalid_argument)
        << "The elements must be of type T";
}

TEST(SumTest, clone)
{
    const ActivationFunctions::Sum<double> sum(Dimensions::Requirement(Data::DataType::type<double>({2, 2})), {1});
    const std::unique_ptr<ActivationFunctions::ActivationFunction> clone = sum.cloneUniquePtr();

    EXPECT_EQ(clone->name(), "Sum");
    EXPECT_EQ(clone->inputDimensions(), sum.inputDimensions());
    EXPECT_EQ(clone->outputDimension(), sum.outputDimension()) << "The axes are kept";
    EXPECT_EQ(clone->execute(Data::DataValue::array2d(std::vector<std::vector<double>>{{1.0, 2.0}, {3.0, 4.0}})),
              Data::DataValue::array1d(std::vector<double>{3.0, 7.0}));
}
