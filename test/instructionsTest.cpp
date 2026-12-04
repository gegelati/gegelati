#include <gtest/gtest.h>

#include <functional>

#include "instructions/addPrimitiveType.h"
#include "instructions/lambdaInstruction.h"
#include "instructions/multByConstant.h"
#include "instructions/set.h"


TEST(InstructionsTest, ConstructorDestructorCall)
{
    ASSERT_NO_THROW({
        Instructions::Instruction* instruction =
            new Instructions::AddPrimitiveType<double>();
        delete instruction;
    });
}

TEST(InstructionsTest, OperandListAndNbParam)
{
    Instructions::AddPrimitiveType<double> instruction;
    ASSERT_EQ(instruction.getNbOperands(), 2);
    ASSERT_EQ(instruction.getOperandTypes().at(0).elementType, &typeid(double));
    ASSERT_EQ(instruction.getOperandTypes().at(1).elementType, &typeid(double));
}

TEST(InstructionsTest, CheckArgumentTypes)
{
    Instructions::AddPrimitiveType<double> instruction;

    Data::DataView dvFirst(2.5);
    Data::DataView dvSecond(5.6);
    Data::DataView dvWrong(5);

    EXPECT_TRUE(instruction.checkOperandTypes(
        {dvFirst, dvSecond}));
    EXPECT_FALSE(instruction.checkOperandTypes(
        {dvFirst}));
    EXPECT_FALSE(instruction.checkOperandTypes(
        {dvFirst, dvWrong}));
}

TEST(InstructionsTest, Execute)
{
    Instructions::AddPrimitiveType<double> instruction;
    double first = 2.6;
    double second = 5.5;
    int wrong = 3;

    const Data::DataValue result = instruction.execute(
        {Data::DataView(first), Data::DataView(second)});
    EXPECT_DOUBLE_EQ(result.getScalar<double>(), 8.1);
    EXPECT_THROW(instruction.execute(
                     {Data::DataView(first),
                      Data::DataView(wrong)}),
                 std::invalid_argument);
}

TEST(InstructionsTest, SetStoresInstructions)
{
    Instructions::Set set;
    auto first = std::make_shared<Instructions::AddPrimitiveType<double>>();
    auto second = std::make_shared<Instructions::AddPrimitiveType<float>>();

    EXPECT_TRUE(set.add(first));
    EXPECT_TRUE(set.add(second));
    EXPECT_EQ(set.getNbInstructions(), 2);
    EXPECT_EQ(&set.getInstruction(1), second.get());
}

#ifdef CODE_GENERATION
TEST(InstructionsTest, ConstructorsWithPrintTemplates)
{
    Instructions::AddPrimitiveType<double> add("$0 = $1 + $2;");
    Instructions::MultByConstant<int> multiply("$0 = $1 * $2;");
    Instructions::LambdaInstruction<double, double, double> lambda(
        std::function<double(double, double)>{
            [](double first, double second) { return first - second; }},
        "$0 = $1 - $2;");

    EXPECT_TRUE(add.isPrintable());
    EXPECT_TRUE(multiply.isPrintable());
    EXPECT_TRUE(lambda.isPrintable());
}
#endif

TEST(InstructionTest, handleInputTypes)
{
    auto unary = [](double a) -> double { return a; };
    Instructions::LambdaInstruction<double, double> iUnary(unary);

    ASSERT_TRUE(iUnary.handleInputTypes({Data::DataType::type<double>()}));
    ASSERT_TRUE(iUnary.handleInputTypes({Data::DataType::type<float>(), Data::DataType::type<double>()}));
    ASSERT_FALSE(iUnary.handleInputTypes({Data::DataType::type<float>()}));
    ASSERT_FALSE(iUnary.handleInputTypes({}));

    auto binary = [](double a, double b) -> double { return a + b; };
    Instructions::LambdaInstruction<double, double, double> iBinary(binary);

    // The same input can satisfy multiple operands.
    ASSERT_TRUE(iBinary.handleInputTypes({Data::DataType::type<double>()}));
    ASSERT_TRUE(iBinary.handleInputTypes({Data::DataType::type<double>(), Data::DataType::type<double>()}));
    ASSERT_TRUE(iBinary.handleInputTypes({Data::DataType::type<double>(), Data::DataType::type<float>()}));
    ASSERT_FALSE(iBinary.handleInputTypes({Data::DataType::type<float>(), Data::DataType::type<int>()}));

    auto mixed = [](double a, float b) -> double { return a + b; };
    Instructions::LambdaInstruction<double, double, float> iMixed(mixed);

    ASSERT_TRUE(iMixed.handleInputTypes({
        Data::DataType::type<double>(),
        Data::DataType::type<float>()
    }));
    ASSERT_FALSE(iMixed.handleInputTypes({Data::DataType::type<double>()}));
    ASSERT_FALSE(iMixed.handleInputTypes({Data::DataType::type<float>()}));
    ASSERT_FALSE(iMixed.handleInputTypes({Data::DataType::type<int>()}));
}

TEST(InstructionTest, handleInputTypesArrayShapes)
{
    Instructions::LambdaInstruction<
        double,
        const double[16][17],
        const double[16][16]
    > instruction([](const double a[16][17], const double b[16][16]) -> double {
        return 0.0;
    });

    ASSERT_TRUE(instruction.handleInputTypes({
        Data::DataType::type<double>({16, 17}),
        Data::DataType::type<double>({16, 16})
    }));

    ASSERT_FALSE(instruction.handleInputTypes({
        Data::DataType::type<double>({16, 16})
    }));

    ASSERT_TRUE(instruction.handleInputTypes({
        Data::DataType::type<double>({16, 17})
    }));

    ASSERT_FALSE(instruction.handleInputTypes({
        Data::DataType::type<double>({3, 3}),
        Data::DataType::type<double>({4, 4})
    }));

    ASSERT_FALSE(instruction.handleInputTypes({
        Data::DataType::type<float>({16, 17}),
        Data::DataType::type<float>({16, 16})
    }));

    ASSERT_TRUE(instruction.handleInputTypes({
        Data::DataType::type<float>({3, 3}),
        Data::DataType::type<double>({16, 17}),
        Data::DataType::type<double>({16, 16})
    }));
}

TEST(InstructionTest, handleInputTypesRegression)
{
    Instructions::LambdaInstruction<
        double,
        const double[16][17],
        const double[16][16]
    > instruction([](const double a[16][17], const double b[16][16]) -> double {
        return 8.0;
    });

    // Only the second operand can be satisfied. The instruction must be rejected.
    ASSERT_FALSE(instruction.handleInputTypes({
        Data::DataType::type<double>({16, 16}),
        Data::DataType::type<float>({16, 16}),
        Data::DataType::type<int>({16, 16}),
        Data::DataType::type<double>({16}),
        Data::DataType::type<float>({16}),
        Data::DataType::type<int>({16}),
        Data::DataType::type<double>(),
        Data::DataType::type<float>(),
        Data::DataType::type<int>()
    }));

    // Both operands can now be satisfied.
    ASSERT_TRUE(instruction.handleInputTypes({
        Data::DataType::type<double>({16, 17}),
        Data::DataType::type<double>({16, 16})
    }));
}

TEST(InstructionTest, handleOutputType)
{
    Instructions::LambdaInstruction<double, double> instruction(
        [](double a) -> double { return a; }
    );

    ASSERT_TRUE(instruction.handleOutputType(Data::DataType::type<double>()));
    ASSERT_TRUE(instruction.handleOutputType(Data::DataType::type<double>({4})));
    ASSERT_FALSE(instruction.handleOutputType(Data::DataType::type<float>()));
}

TEST(InstructionTest, defaultExecution)
{
    Instructions::AddPrimitiveType<double> instruction;
    const double first = 2.0;
    const double second = 3.0;
    const std::vector<Data::DataView> operands{Data::DataView(first), Data::DataView(second)};

    // By default, the result is computed then copied in the destination.
    Data::DataValue destination = Data::DataValue::zeros<double>({3});
    instruction.executeInto(operands, destination, 1);
    EXPECT_EQ(destination, Data::DataValue::array1d(std::vector<double>{0.0, 5.0, 0.0}));

    // The execution of the base class only checks the operands.
    EXPECT_THROW(instruction.Instructions::Instruction::execute({}), std::invalid_argument);
    EXPECT_THROW(instruction.Instructions::Instruction::execute(operands), std::logic_error);
}
