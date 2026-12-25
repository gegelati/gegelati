#include <gtest/gtest.h>

#include "constraints/numericRange.h"
#include "evaluation/reinforcementEnvironment.h"


class FakeReinforcementEnvironment : public Evaluation::ReinforcementEnvironment
{
  protected:
    void applyAction(const Data::DataValue& action) override
    {
        this->nbAppliedActions++;
    }

  public:
    /// Number of calls to applyAction.
    size_t nbAppliedActions = 0;

    FakeReinforcementEnvironment() : ReinforcementEnvironment({Dimensions::Requirement(Data::DataType::type<int>({3}))}, Dimensions::Requirement(Data::DataType::type<double>()), 42) {};

    void reset(size_t seed = 0) override
    {
        this->dataSources.clear();
        this->dataSources.push_back(Data::DataValue::array1d<int[3]>({static_cast<int>(seed), 2, 3}));
    }

    void setWrongSource(const Data::DataValue& value) {
        this->dataSources.push_back(value.clone());
    }

    double getLastReward() const override
    {
        return 1.5;
    }

    bool isTerminal() const override
    {
        return false;
    }
};


TEST(ReinforcementEnvironmentTest, Constructor)
{
    Evaluation::ReinforcementEnvironment* environment = nullptr;

    ASSERT_NO_THROW(environment = new FakeReinforcementEnvironment()) << "Construction failed";

    ASSERT_NO_THROW(delete environment) << "Destruction failed";
}


TEST(ReinforcementEnvironmentTest, Clonable)
{
    FakeReinforcementEnvironment environment;

    ASSERT_FALSE(environment.isCopyable()) << "Default behavior of isCopyable should be false";
    ASSERT_EQ(environment.cloneSharedPtr(), nullptr) << "Default behavior of cloneUniquePtr should return nullptr";
}


TEST(ReinforcementEnvironmentTest, getDimensions)
{
    FakeReinforcementEnvironment environment;

    ASSERT_EQ(environment.getInputDimensions().size(), 1) << "Environment should have one input dimension";
    ASSERT_EQ(environment.getInputDimensions().at(0), Dimensions::Requirement(Data::DataType::type<int>({3}))) << "Input dimension should match the expected requirement";
    ASSERT_EQ(environment.getOutputDimension(), Dimensions::Requirement(Data::DataType::type<double>())) << "Output dimension should match the expected requirement";
}


TEST(ReinforcementEnvironmentTest, getDataSources)
{
    FakeReinforcementEnvironment environment;
    ASSERT_THROW(environment.getDataSources(), std::runtime_error) << "Should throw before reset (and setting datasources)";

    ASSERT_NO_THROW(environment.reset()) << "Reset should initialize the data sources";
    ASSERT_NO_THROW(environment.getDataSources()) << "Getting valid data sources should not throw";
    ASSERT_EQ(environment.getDataSources().size(), 1) << "Environment should contain one data source";
    ASSERT_EQ(environment.getDataSources().at(0), Data::DataValue::array1d<int[3]>({0, 2, 3})) << "Data source should contain the expected values";

    environment.setWrongSource(Data::DataValue::scalar<float>(0.2f));
    ASSERT_THROW(environment.getDataSources(), std::runtime_error) << "Should throw with wrong sources";
}


TEST(ReinforcementEnvironmentTest, getMaxSteps)
{
    FakeReinforcementEnvironment environment;

    ASSERT_EQ(environment.getMaxSteps(), 42) << "Maximum number of steps should match the value provided to the constructor";
}


TEST(ReinforcementEnvironmentTest, doAction)
{
    FakeReinforcementEnvironment environment;

    ASSERT_NO_THROW(environment.doAction(Data::DataValue::scalar<double>(1.0))) << "A valid action should not throw";
    ASSERT_EQ(environment.nbAppliedActions, 1) << "A valid action should be applied";
    ASSERT_THROW(environment.doAction(Data::DataValue::scalar<int>(1)), std::runtime_error) << "An action with an invalid type should throw";
    ASSERT_THROW(environment.doAction(Data::DataValue::array1d<int[3]>({1, 2, 3})), std::runtime_error) << "An action with an invalid requirement should throw";
    ASSERT_EQ(environment.nbAppliedActions, 1) << "An invalid action should not be applied";
}


TEST(ReinforcementEnvironmentTest, reset)
{
    FakeReinforcementEnvironment environment;

    ASSERT_NO_THROW(environment.reset()) << "Reset should not throw";
    ASSERT_EQ(environment.getDataSources().at(0), Data::DataValue::array1d<int[3]>({0, 2, 3})) << "Reset with default seed should initialize the expected data source";

    ASSERT_NO_THROW(environment.reset(10)) << "Reset with a seed should not throw";
    ASSERT_EQ(environment.getDataSources().at(0), Data::DataValue::array1d<int[3]>({10, 2, 3})) << "Reset should use the provided seed";
}


TEST(ReinforcementEnvironmentTest, getLastReward)
{
    FakeReinforcementEnvironment environment;

    ASSERT_EQ(environment.getLastReward(), 1.5) << "Last reward should match the expected value";
}


TEST(ReinforcementEnvironmentTest, isTerminal)
{
    FakeReinforcementEnvironment environment;

    ASSERT_FALSE(environment.isTerminal()) << "Fake environment should not be terminal";
}


TEST(ReinforcementEnvironmentTest, render)
{
    FakeReinforcementEnvironment environment;

    ASSERT_THROW(environment.render(), std::runtime_error) << "An environment that does not override render should throw when rendered";
}

class FakeDiscreteEnvironment : public Evaluation::DiscreteReinforcementEnvironment
{
  protected:
    void applyAction(const Data::DataValue& action) override
    {
        this->lastAction = action.getScalar<size_t>();
    }

  public:
    /// Last action given to applyAction.
    size_t lastAction = SIZE_MAX;

    FakeDiscreteEnvironment(size_t nbActions = 4) : DiscreteReinforcementEnvironment({Dimensions::Requirement(Data::DataType::type<int>())}, nbActions, 42) {};

    void reset(size_t seed = 0) override {}
    double getLastReward() const override { return 0.0; }
    bool isTerminal() const override { return false; }
};


TEST(DiscreteReinforcementEnvironmentTest, Constructor)
{
    FakeDiscreteEnvironment environment;

    ASSERT_EQ(environment.getNbActions(), 4) << "Number of actions should match the value provided to the constructor";
    ASSERT_EQ(environment.getMaxSteps(), 42) << "Maximum number of steps should match the value provided to the constructor";
    ASSERT_EQ(environment.getOutputDimension(), Dimensions::Requirement(Data::DataType::type<size_t>(), Constraints::NumericRange<size_t>::between(0, 3))) << "Output dimension should be a size_t between 0 and N - 1";
    ASSERT_THROW(FakeDiscreteEnvironment(0), std::invalid_argument) << "An environment without actions should throw";
}


TEST(DiscreteReinforcementEnvironmentTest, doAction)
{
    FakeDiscreteEnvironment environment;

    ASSERT_NO_THROW(environment.doAction(Data::DataValue::scalar<size_t>(0))) << "The first action should be valid";
    ASSERT_EQ(environment.lastAction, 0) << "The action should be given to applyAction";
    ASSERT_NO_THROW(environment.doAction(Data::DataValue::scalar<size_t>(3))) << "The last action should be valid";
    ASSERT_EQ(environment.lastAction, 3) << "The action should be given to applyAction";

    ASSERT_THROW(environment.doAction(Data::DataValue::scalar<size_t>(4)), std::runtime_error) << "An action out of range should throw";
    ASSERT_THROW(environment.doAction(Data::DataValue::scalar<double>(1.0)), std::runtime_error) << "An action of the wrong type should throw";
    ASSERT_EQ(environment.lastAction, 3) << "An invalid action should not be applied";
}


class FakeContinuousEnvironment : public Evaluation::ContinuousReinforcementEnvironment
{
  protected:
    void applyAction(const Data::DataValue& action) override
    {
        std::shared_ptr<const double[]> values = action.getData<double>();
        this->lastActions.assign(values.get(), values.get() + this->getNbActions());
    }

  public:
    /// Last actions given to applyAction.
    std::vector<double> lastActions;

    FakeContinuousEnvironment(size_t nbActions = 2, double minAction = -1.0, double maxAction = 1.0)
        : ContinuousReinforcementEnvironment({Dimensions::Requirement(Data::DataType::type<int>())}, nbActions, minAction, maxAction, 42) {};

    void reset(size_t seed = 0) override {}
    double getLastReward() const override { return 0.0; }
    bool isTerminal() const override { return false; }
};


TEST(ContinuousReinforcementEnvironmentTest, Constructor)
{
    FakeContinuousEnvironment environment;

    ASSERT_EQ(environment.getNbActions(), 2) << "Number of actions should match the value provided to the constructor";
    ASSERT_EQ(environment.getMinAction(), -1.0) << "Minimum should match the value provided to the constructor";
    ASSERT_EQ(environment.getMaxAction(), 1.0) << "Maximum should match the value provided to the constructor";
    ASSERT_EQ(environment.getMaxSteps(), 42) << "Maximum number of steps should match the value provided to the constructor";
    ASSERT_EQ(environment.getOutputDimension(), Dimensions::Requirement(Data::DataType::type<double>({2}), Constraints::NumericRange<double>::between(-1.0, 1.0))) << "Output dimension should be N doubles in the range";
    ASSERT_THROW(FakeContinuousEnvironment(0), std::invalid_argument) << "An environment without actions should throw";
    ASSERT_THROW(FakeContinuousEnvironment(2, 1.0, -1.0), std::invalid_argument) << "A minimum greater than the maximum should throw";
}


TEST(ContinuousReinforcementEnvironmentTest, doAction)
{
    FakeContinuousEnvironment environment;

    ASSERT_NO_THROW(environment.doAction(Data::DataValue::array1d<double[2]>({-1.0, 0.5}))) << "An action in the range should be valid";
    ASSERT_EQ(environment.lastActions, std::vector<double>({-1.0, 0.5})) << "The values should be given to applyAction";

    ASSERT_THROW(environment.doAction(Data::DataValue::array1d<double[2]>({0.0, 1.5})), std::runtime_error) << "A value out of the range should throw";
    ASSERT_THROW(environment.doAction(Data::DataValue::array1d<double[3]>({0.0, 0.0, 0.0})), std::runtime_error) << "An action with the wrong size should throw";
    ASSERT_THROW(environment.doAction(Data::DataValue::scalar<double>(0.0)), std::runtime_error) << "A scalar action should throw";
    ASSERT_THROW(environment.doAction(Data::DataValue::array1d<float[2]>({0.0f, 0.0f})), std::runtime_error) << "An action of the wrong type should throw";
    ASSERT_EQ(environment.lastActions, std::vector<double>({-1.0, 0.5})) << "An invalid action should not be applied";
}
