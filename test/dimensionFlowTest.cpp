#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "activationFunctions/argMax.h"
#include "activationFunctions/tanh.h"
#include "constraints/numericRange.h"
#include "data/dataValue.h"
#include "dimensions/dimensionFlow.h"
#include "dimensions/requirement.h"

TEST(DimensionFlowTest, constructor)
{
    const Dimensions::Requirement array(Data::DataType::type<double>({4}));
    const Dimensions::Requirement scalar(Data::DataType::type<int>());

    const Dimensions::DimensionFlow flow({array, scalar});
    ASSERT_EQ(flow.getInputDimensions().size(), 2u);
    EXPECT_EQ(flow.getInputDimensions()[0], array);
    EXPECT_EQ(flow.getInputDimensions()[1], scalar);

    // Without layer, there is no output.
    EXPECT_FALSE(flow.isValid());
    EXPECT_THROW(flow.getOutputDimension(), std::logic_error);
    EXPECT_FALSE(flow.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>())));

    EXPECT_THROW(Dimensions::DimensionFlow({}), std::runtime_error) << "At least one input is needed";
    EXPECT_THROW(Dimensions::DimensionFlow({Dimensions::Requirement(Data::DataType{})}), std::runtime_error) << "The inputs need an element type";
}

TEST(DimensionFlowTest, firstLayerUsesTheInputsOfTheFlow)
{
    const Dimensions::Requirement array(Data::DataType::type<double>({4}));
    const Dimensions::Requirement scalar(Data::DataType::type<int>());
    const Dimensions::Requirement output(Data::DataType::type<double>());

    Dimensions::DimensionFlow flow({array});
    EXPECT_TRUE(flow.addLayer("first", {array}, output));
    EXPECT_TRUE(flow.isValid());
    EXPECT_EQ(flow.getOutputDimension(), output);

    // The inputs of the layer must accept the inputs of the flow, one by one.
    Dimensions::DimensionFlow wrongShape({array});
    EXPECT_FALSE(wrongShape.addLayer("first", {Dimensions::Requirement(Data::DataType::type<double>({5}))}, output));
    EXPECT_FALSE(wrongShape.isValid());

    Dimensions::DimensionFlow wrongType({array});
    EXPECT_FALSE(wrongType.addLayer("first", {Dimensions::Requirement(Data::DataType::type<float>({4}))}, output));
    EXPECT_FALSE(wrongType.isValid());

    Dimensions::DimensionFlow tooManyInputs({array});
    EXPECT_FALSE(tooManyInputs.addLayer("first", {array, scalar}, output));
    EXPECT_FALSE(tooManyInputs.isValid());

    Dimensions::DimensionFlow twoInputs({array, scalar});
    EXPECT_FALSE(twoInputs.addLayer("first", {scalar, array}, output)) << "The inputs are checked in order";
    EXPECT_FALSE(Dimensions::DimensionFlow({array, scalar}).addLayer("first", {array, Dimensions::Requirement(Data::DataType::type<float>())}, output));
    EXPECT_FALSE(Dimensions::DimensionFlow({array, scalar}).addLayer("first", {array}, output));
    Dimensions::DimensionFlow validTwoInputs({array, scalar});
    EXPECT_TRUE(validTwoInputs.addLayer("first", {array, scalar}, output));
    EXPECT_TRUE(validTwoInputs.isValid());
}

TEST(DimensionFlowTest, nextLayersUseTheOutputOfThePreviousLayer)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({4}));
    const Dimensions::Requirement first(Data::DataType::type<double>());
    const Dimensions::Requirement second(Data::DataType::type<float>());
    const Dimensions::Requirement third(Data::DataType::type<int>({2}));

    Dimensions::DimensionFlow flow({input});
    ASSERT_TRUE(flow.addLayer("first", {input}, first));
    ASSERT_TRUE(flow.addLayer("second", {first}, second));
    ASSERT_TRUE(flow.addLayer("third", {second}, third));
    EXPECT_TRUE(flow.isValid());
    EXPECT_EQ(flow.getOutputDimension(), third) << "The output of the flow is the output of the last layer";

    Dimensions::DimensionFlow invalid({input});
    ASSERT_TRUE(invalid.addLayer("first", {input}, first));
    EXPECT_FALSE(invalid.addLayer("second", {input}, second)) << "The second layer does not receive the inputs of the flow";
    EXPECT_FALSE(invalid.isValid());
    EXPECT_EQ(invalid.getOutputDimension(), second) << "The output is updated even if the layer is incompatible";

    EXPECT_TRUE(invalid.addLayer("third", {second}, third));
    EXPECT_FALSE(invalid.isValid()) << "A compatible layer does not make the flow valid again";
}

TEST(DimensionFlowTest, layersCheckTheConstraints)
{
    const Dimensions::Requirement input(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-1.0, 1.0));
    const Dimensions::Requirement output(Data::DataType::type<double>());

    EXPECT_TRUE(Dimensions::DimensionFlow({input}).addLayer("wider", {Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-2.0, 2.0))}, output));
    EXPECT_FALSE(Dimensions::DimensionFlow({input}).addLayer("narrower", {Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-0.5, 0.5))}, output));
    EXPECT_TRUE(Dimensions::DimensionFlow({input}).addLayer("unconstrained", {output}, output));

    // The output of the flow is compatible with a consumer accepting all its values.
    Dimensions::DimensionFlow flow({Dimensions::Requirement(Data::DataType::type<double>({4}))});
    ASSERT_TRUE(flow.addLayer("layer", flow.getInputDimensions(), input));
    EXPECT_TRUE(flow.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-2.0, 2.0))));
    EXPECT_FALSE(flow.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>(), Constraints::NumericRange<double>::between(-0.5, 0.5))));
    EXPECT_FALSE(flow.isCompatibleWith(Dimensions::Requirement(Data::DataType::type<float>())));
}

TEST(DimensionFlowTest, acceptsRequirements)
{
    const Dimensions::Requirement array(Data::DataType::type<double>({4}));
    const Dimensions::Requirement scalar(Data::DataType::type<int>());

    EXPECT_TRUE(Dimensions::DimensionFlow::acceptsRequirements({array}, {array}));
    EXPECT_TRUE(Dimensions::DimensionFlow::acceptsRequirements({array, scalar}, {array, scalar}));
    EXPECT_FALSE(Dimensions::DimensionFlow::acceptsRequirements({array}, {array, scalar}));
    EXPECT_FALSE(Dimensions::DimensionFlow::acceptsRequirements({array}, {Dimensions::Requirement(Data::DataType::type<float>({4}))}));
    EXPECT_FALSE(Dimensions::DimensionFlow::acceptsRequirements({array, scalar}, {array, Dimensions::Requirement(Data::DataType::type<float>())}));
}

TEST(DimensionFlowTest, summary)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({4}));
    const Dimensions::Requirement output(Data::DataType::type<double>());

    Dimensions::DimensionFlow flow({input});
    EXPECT_EQ(flow.summary(),
              "=== Dimension Flow Summary ===\n"
              "\n"
              "Inputs (1):\n"
              "  * " + input.summary() + "\n"
              "\n"
              "Pipeline (0 layers):\n"
              "Overall: VALID\n");
    EXPECT_EQ(flow.summary(">> ").rfind(">> === Dimension Flow Summary ===", 0), 0u) << "Each line starts with the prefix";

    ASSERT_TRUE(flow.addLayer("Normalize", {input}, output));
    ASSERT_TRUE(flow.addLayer("Second", {output}, Dimensions::Requirement(Data::DataType::type<float>())));
    const std::string valid = flow.summary();
    for(const std::string& expected: {"Pipeline (2 layers):", "Layer 1: Normalize", "Input (0):", "Output:", "Compatible: YES", "Overall: VALID"}) {
        EXPECT_NE(valid.find(expected), std::string::npos) << expected << " missing in:\n" << valid;
    }

    Dimensions::DimensionFlow invalid({input});
    ASSERT_FALSE(invalid.addLayer("Invalid", {Dimensions::Requirement(Data::DataType::type<float>({4}))}, output));
    const std::string summary = invalid.summary();
    for(const std::string& expected: {"Compatible: NO", "[INCOMPATIBLE INPUT]", "Overall: INVALID"}) {
        EXPECT_NE(summary.find(expected), std::string::npos) << expected << " missing in:\n" << summary;
    }
}

TEST(DimensionFlowTest, activationFunctionsAsLayers)
{
    const Dimensions::Requirement input(Data::DataType::type<double>({4}));
    const ActivationFunctions::Tanh<double> tanh(input);
    const ActivationFunctions::ArgMax<double> argmax(tanh.outputDimension());

    Dimensions::DimensionFlow flow({input});
    EXPECT_TRUE(flow.addLayer(tanh.name(), tanh.inputDimensions(), tanh.outputDimension()));
    EXPECT_EQ(flow.getOutputDimension(), tanh.outputDimension());
    EXPECT_TRUE(flow.addLayer(argmax.name(), argmax.inputDimensions(), argmax.outputDimension())) << "ArgMax accepts the output of Tanh";
    EXPECT_TRUE(flow.isValid());
}
