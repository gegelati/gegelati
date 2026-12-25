#include <gtest/gtest.h>

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "activationFunctions/argMax.h"
#include "activationFunctions/replaceNaN.h"
#include "activationFunctions/sigmoid.h"
#include "activationFunctions/sum.h"
#include "activationFunctions/tanh.h"
#include "file/codeGeneration.h"
#include "file/populationDotImporter.h"
#include "graphBased/genotypeGenerator.h"
#include "instructions/addPrimitiveType.h"
#include "instructions/lambdaInstruction.h"
#include "learn/fakeRepresentation.h"
#include "mutation/pointMutator.h"
#include "representations/LGP.h"
#include "representations/TPG.h"
#include "util/counterReset.h"
#include "util/nativeType.h"

// Function without C code.
struct NoCodeFunction : ActivationFunctions::ActivationFunction {
    NoCodeFunction(const Dimensions::Requirement& input) : ActivationFunction({input}, input) {}
    std::unique_ptr<ActivationFunction> cloneUniquePtr() const override { return std::make_unique<NoCodeFunction>(this->inputs.at(0)); }
    Data::DataValue execute(const Data::DataValue& value) const override { return value.clone(); }
    std::string name() const override { return "NoCode"; }
};

class CodeGenerationTest : public ::testing::Test
{
  protected:
    /// Shape of the lines of the programs: output register, instruction, then the source and the index of each operand.
    using Lines = std::vector<std::vector<size_t>>;

    /// Instructions 0 (add) and 1 (sub).
    Instructions::Set set;

    /// Inputs of the programs and of the TPG: 8 numbers.
    const Dimensions::Requirement input{Data::DataType::type<double>({8})};

    /// Programs with 8 registers, whose output is the first one: the bids of the TPG.
    std::shared_ptr<Representations::LGP> lgp;

    /// TPG with the actions 0 to 3.
    std::shared_ptr<Representations::TPG> tpg;

    /// Folder of the generated files, removed after the test.
    std::filesystem::path folder;

    virtual void SetUp() override
    {
        CounterReset::counterReset();
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) { return a + b; }, "$0 = $1 + $2;"));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) { return a - b; }, "$0 = $1 - $2;"));
        lgp = makeLGP(1);
        tpg = std::make_shared<Representations::TPG>(std::vector<Dimensions::Requirement>{input}, 4, 1, 10);

        folder = std::filesystem::temp_directory_path() / ("gegelati_codeGeneration_" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
    }

    virtual void TearDown() override
    {
        std::filesystem::remove_all(folder);
    }

    std::shared_ptr<Representations::LGP> makeLGP(size_t nbOutputs)
    {
        return std::make_shared<Representations::LGP>(std::vector<Dimensions::Requirement>{input}, Data::DataType::type<double>({8}), set,
                                                      Data::DataType::type<double>({nbOutputs}), 1, 10);
    }

    std::shared_ptr<const Individual> makeProgram(const Lines& lines, std::shared_ptr<const Representations::LGP> representation = nullptr)
    {
        std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
        for(const std::vector<size_t>& line: lines) {
            group->addNode(std::make_unique<GraphBased::GPNode>(line));
        }
        return std::make_shared<Individual>(representation == nullptr ? lgp : representation, GraphBased::Genotype::singleGroupGenotype(std::move(group)));
    }

    // Program returning in1[index].
    std::shared_ptr<const Individual> makeBid(size_t index)
    {
        return makeProgram({{0, 0, 1, index, 0, 1}});
    }

    // Return an edge of a team, towards an action or another team.
    std::unique_ptr<GraphBased::GPNode> makeEdge(const std::shared_ptr<const Individual>& program, Data::DataValue destination)
    {
        std::unique_ptr<GraphBased::GPNode> node = std::make_unique<GraphBased::GPNode>();
        node->addValue(Data::DataValue::scalar(program));
        node->addValue(std::move(destination));
        return node;
    }

    static Data::DataValue action(size_t index) { return Data::DataValue::scalar<size_t>(index); }
    static Data::DataValue team(const std::shared_ptr<const Individual>& team) { return Data::DataValue::scalar(team); }

    template <typename... Edges> std::shared_ptr<const Individual> makeTeam(Edges... edges)
    {
        std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
        (group->addNode(std::move(edges)), ...);
        return std::make_shared<Individual>(tpg, GraphBased::Genotype::singleGroupGenotype(std::move(group)));
    }

    // Input of 8 numbers, the ones not given are zero.
    static std::vector<Data::DataValue> makeInput(std::vector<double> values)
    {
        values.resize(8, 0.0);
        std::vector<Data::DataValue> inputs;
        inputs.push_back(Data::DataValue::array1d(values));
        return inputs;
    }

    // Return the elements of a value, as doubles.
    static std::vector<double> elementsOf(const Data::DataValue& value)
    {
        std::vector<double> elements;
        for(size_t idx = 0; idx < value.getType().totalElements(); idx++) {
            if(value.getElementType() == typeid(double)) {
                elements.push_back(value.getData<double>()[idx]);
            } else if(value.getElementType() == typeid(float)) {
                elements.push_back(value.getData<float>()[idx]);
            } else if(value.getElementType() == typeid(int)) {
                elements.push_back(value.getData<int>()[idx]);
            } else {
                elements.push_back(static_cast<double>(value.getData<size_t>()[idx]));
            }
        }
        return elements;
    }

    static int runCommand(std::string command)
    {
#ifdef _WIN32
        // cmd removes the first and the last quotes of the command.
        command = "\"" + command + "\"";
#endif
        return std::system(command.c_str());
    }

    // Return the text of all the files of the C code.
    static std::string allText(const std::vector<std::shared_ptr<const Individual>>& individuals)
    {
        std::string text;
        for(const std::pair<const std::string, std::string>& file: File::CodeGeneration::generateFiles(individuals)) {
            text += "// " + file.first + "\n" + file.second;
        }
        return text;
    }

    // Return the number of times a text is found in another one.
    static size_t count(const std::string& text, const std::string& searched)
    {
        size_t nb = 0;
        for(size_t position = text.find(searched); position != std::string::npos; position = text.find(searched, position + 1)) {
            nb++;
        }
        return nb;
    }

    // Generate the C code of an individual and check it, see checkCode for a list.
    void checkCode(const std::shared_ptr<const Individual>& individual, const std::vector<std::vector<Data::DataValue>>& samples)
    {
        checkCode(std::vector<std::shared_ptr<const Individual>>{individual}, samples);
    }

    // Generate the C code of individuals with the same inputs, compile it, run it on some inputs, and check that the results are the ones of the library.
    void checkCode(const std::vector<std::shared_ptr<const Individual>>& individuals, const std::vector<std::vector<Data::DataValue>>& samples)
    {
        for(const std::shared_ptr<const Individual>& individual: individuals) {
            ASSERT_TRUE(individual->isValid());
        }
        ASSERT_NO_THROW(File::CodeGeneration::exportToFolder((folder / "generated").string(), individuals));

        // The program writes the elements of the output of each individual on each sample, one per line.
        std::ofstream main(folder / "main.c");
        main.precision(17);
        main << "#include <math.h>\n#include <stdio.h>\n#include \"generated/inference.h\"\n\nint main(void)\n{\n";
        for(const std::vector<Data::DataValue>& sample: samples) {
            main << "\t{\n";
            std::string arguments;
            for(size_t idx = 0; idx < sample.size(); idx++) {
                main << "\t\tconst " << Util::NativeType::get(sample.at(idx).getType()).name << " in" << idx + 1 << "[] = {";
                for(const double element: elementsOf(sample.at(idx))) {
                    if(std::isnan(element)) {
                        main << "NAN, ";
                    } else if(std::isinf(element)) {
                        main << (element > 0 ? "INFINITY, " : "-INFINITY, ");
                    } else {
                        main << element << ", ";
                    }
                }
                main << "};\n";
                arguments += "in" + std::to_string(idx + 1) + ", ";
            }
            for(const std::shared_ptr<const Individual>& individual: individuals) {
                const Data::DataType& outputType = individual->getRepresentation().getDimensionFlow().getOutputDimension().getDataType();
                main << "\t\t{\n\t\t\t" << Util::NativeType::get(outputType).name << " output[" << outputType.totalElements() << "];\n"
                     << "\t\t\tinference" << (individuals.size() == 1 ? "" : "_" + File::CodeGeneration::functionName(*individual)) << "(" << arguments << "output);\n"
                     << "\t\t\tfor (int i = 0; i < " << outputType.totalElements() << "; i++) { printf(\"%.17g\\n\", (double)output[i]); }\n\t\t}\n";
            }
            main << "\t}\n";
        }
        main << "\treturn 0;\n}\n";
        main.close();

        // Compile and run it.
        const std::string build = (folder / "build").string();
        const std::string log = " > \"" + (folder / "log.txt").string() + "\" 2>&1";
        const std::string compiler = std::string(TESTS_GENERATOR).find("Visual Studio") == std::string::npos ? " -DCMAKE_C_COMPILER=\"" TESTS_C_COMPILER "\"" : "";
        const bool isBuilt = runCommand("\"" TESTS_CMAKE "\" -S \"" TESTS_DAT_PATH "codeGeneration\" -B \"" + build + "\" -G \"" TESTS_GENERATOR "\" -DCMAKE_BUILD_TYPE=Release"
                                        + compiler + " -DSOURCES_PATH=\"" + folder.generic_string() + "\"" + log) == 0
                             && runCommand("\"" TESTS_CMAKE "\" --build \"" + build + "\" --clean-first --config Release" + log) == 0;
        if(!isBuilt) {
            std::ifstream logFile(folder / "log.txt");
            std::ostringstream logText;
            logText << logFile.rdbuf();
            FAIL() << logText.str() << allText(individuals);
        }
        ASSERT_EQ(runCommand("\"" + (folder / "build" / "inference").string() + "\" > \"" + (folder / "results.txt").string() + "\""), 0);

        // Compare the results.
        std::ifstream results(folder / "results.txt");
        std::string line;
        for(size_t idxSample = 0; idxSample < samples.size(); idxSample++) {
            for(const std::shared_ptr<const Individual>& individual: individuals) {
                for(const double expected: elementsOf(individual->execute(samples.at(idxSample)))) {
                    ASSERT_TRUE(static_cast<bool>(std::getline(results, line))) << "Missing result";
                    const double result = std::strtod(line.c_str(), nullptr);
                    if(std::isnan(expected)) {
                        ASSERT_TRUE(std::isnan(result)) << "Sample " << idxSample << ": " << line;
                    } else {
                        ASSERT_DOUBLE_EQ(result, expected) << "Sample " << idxSample << "\n" << allText(individuals);
                    }
                }
            }
        }
        ASSERT_FALSE(static_cast<bool>(std::getline(results, line))) << "Too many results";
    }

    // Check the code of a TPG, and the action expected for each input.
    void checkActions(const std::shared_ptr<const Individual>& individual, const std::vector<std::pair<size_t, std::vector<double>>>& cases)
    {
        std::vector<std::vector<Data::DataValue>> samples;
        for(const std::pair<size_t, std::vector<double>>& testCase: cases) {
            samples.push_back(makeInput(testCase.second));
            ASSERT_EQ(individual->execute(samples.back()).getScalar<size_t>(), testCase.first);
        }
        checkCode(individual, samples);
    }

    // Check the code of an individual, and the numbers expected for one input.
    void checkNumbers(const std::shared_ptr<const Individual>& individual, const std::vector<double>& inputValues, const std::vector<double>& expected)
    {
        std::vector<std::vector<Data::DataValue>> samples;
        samples.push_back(makeInput(inputValues));
        const std::vector<double> numbers = elementsOf(individual->execute(samples.back()));
        ASSERT_EQ(numbers.size(), expected.size());
        for(size_t idx = 0; idx < numbers.size(); idx++) {
            EXPECT_NEAR(numbers.at(idx), expected.at(idx), 1e-6);
        }
        checkCode(individual, samples);
    }
};

// ---- The cases of the former generator of TPG (tpgGenerationEngineTest), with the same graphs and the same data.

TEST_F(CodeGenerationTest, OneLeafNoInstruction)
{
    // The only line is an intron.
    checkActions(makeTeam(makeEdge(makeProgram({{5, 0, 0, 0, 0, 0}}), action(1))), {{1, {}}});
}

TEST_F(CodeGenerationTest, OneLeaf)
{
    checkActions(makeTeam(makeEdge(makeProgram({{0, 1, 1, 0, 0, 1}}), action(1))), {{1, {4.5}}});
}

TEST_F(CodeGenerationTest, TwoLeaves)
{
    checkActions(makeTeam(makeEdge(makeProgram({{0, 0, 1, 0, 1, 1}}), action(1)),
                          makeEdge(makeProgram({{0, 0, 1, 0, 1, 2}}), action(2))),
                 {{2, {4.5, 6.8, 9.4}}, {1, {4.5, 6.8, 2.4}}});
}

TEST_F(CodeGenerationTest, ThreeLeaves)
{
    // The first case has two equal bids: the last one wins.
    checkActions(makeTeam(makeEdge(makeProgram({{0, 0, 1, 0, 1, 1}}), action(1)),
                          makeEdge(makeProgram({{0, 0, 1, 0, 1, 2}}), action(2)),
                          makeEdge(makeProgram({{0, 0, 1, 0, 1, 3}}), action(3))),
                 {{3, {0, 1.5, 2.4, 2.4}}, {3, {0, 1.5, 2.4, 3.4}}, {2, {0, 2.4, 2.7, 2.4}}, {1, {0, 3.5, 2.4, 2.4}}});
}

TEST_F(CodeGenerationTest, OneTeamOneLeaf)
{
    const std::shared_ptr<const Individual> T1 = makeTeam(makeEdge(makeProgram({{0, 1, 1, 0, 1, 1}}), action(1)));
    checkActions(makeTeam(makeEdge(makeBid(0), team(T1))), {{1, {4.5, 6.8}}});
}

TEST_F(CodeGenerationTest, OneTeamTwoLeaves)
{
    const std::shared_ptr<const Individual> T1 = makeTeam(makeEdge(makeProgram({{0, 1, 1, 0, 1, 1}}), action(1)),
                                                          makeEdge(makeProgram({{0, 0, 1, 0, 1, 1}}), action(2)));
    checkActions(makeTeam(makeEdge(makeBid(0), team(T1))), {{2, {4.5, 6.8}}, {1, {4.5, -6.8}}});
}

TEST_F(CodeGenerationTest, TwoTeams)
{
    const std::shared_ptr<const Individual> T2 = makeTeam(makeEdge(makeProgram({{0, 0, 1, 1, 1, 4}}), action(2)));
    const std::shared_ptr<const Individual> T1 = makeTeam(makeEdge(makeProgram({{0, 0, 1, 1, 1, 2}}), action(1)),
                                                          makeEdge(makeProgram({{0, 0, 1, 1, 1, 3}}), team(T2)));
    checkActions(makeTeam(makeEdge(makeProgram({{0, 0, 1, 0, 1, 1}}), team(T1))),
                 {{2, {4.5, 6.8, 2.4, 4.5, 6.8, 9.4}}, {1, {4.5, 6.8, 2.4, 1.5, 6.8, 9.4}}, {2, {4.5, 6.8, 2.4, 4.5, 6.8, 4.4}}});
}

TEST_F(CodeGenerationTest, TwoTeamsNegativeBid)
{
    const std::shared_ptr<const Individual> T2 = makeTeam(makeEdge(makeProgram({{0, 0, 1, 1, 1, 4}}), action(2)),
                                                          makeEdge(makeProgram({{0, 0, 1, 1, 1, 6}}), action(3)));
    const std::shared_ptr<const Individual> T1 = makeTeam(makeEdge(makeProgram({{0, 1, 1, 1, 1, 2}}), action(1)),
                                                          makeEdge(makeProgram({{0, 0, 1, 1, 1, 3}}), team(T2)));
    checkActions(makeTeam(makeEdge(makeProgram({{0, 0, 1, 0, 1, 1}}), team(T1))),
                 {{2, {4.5, 2.4, 6.8, 4.5, 10.8, 9.4, 1.9}}, {1, {4.5, 2.4, 6.8, -7.5, 10.8, 9.4, 1.9}},
                  {2, {4.5, 2.4, 6.8, 1.5, 6.8, 9.4, 1.9}}, {3, {4.5, 2.4, 6.8, 1.5, 1.9, 9.4, 6.8}}});
}

TEST_F(CodeGenerationTest, ThreeTeamsThreeLeaves)
{
    // T3 is the destination of the two other teams: its function is written once.
    const std::shared_ptr<const Individual> T3 = makeTeam(makeEdge(makeBid(5), action(2)));
    const std::shared_ptr<const Individual> T2 = makeTeam(makeEdge(makeBid(3), action(0)), makeEdge(makeBid(4), team(T3)));
    const std::shared_ptr<const Individual> T1 = makeTeam(makeEdge(makeBid(0), team(T2)), makeEdge(makeBid(1), action(1)), makeEdge(makeBid(2), team(T3)));
    checkActions(T1, {{2, {4.5, 2.8, 3.4, 1.3, 5.2, 2.25, 3.2}}, {0, {4.5, 2.8, 3.4, 1.3, 0.7, 2.25, 3.2}}, {2, {4.5, 2.8, 3.4, 1.3, 5.2, 2.25, 2.2}},
                      {1, {4.5, 4.8, 3.4, 1.3, 5.2, 2.25, 3.2}}, {2, {4.5, 2.8, 5.4, 1.3, 5.2, 2.25, 3.2}}, {2, {4.5, 2.8, 5.4, 1.3, 5.2, 2.25, 2.2}},
                      {2, {4.5, 2.8, 5.4, 1.3, 0.7, 2.25, 3.2}}});
}

// The three former continuous cases. A TPG only returns an action now: the program of the chosen action is tested alone, as an LGP.

TEST_F(CodeGenerationTest, ContinuousTanh)
{
    const std::shared_ptr<Representations::LGP> representation = makeLGP(3);
    representation->addOutputFunction(std::make_unique<ActivationFunctions::Tanh<double>>(representation->getDimensionFlow().getOutputDimension()));
    checkNumbers(makeProgram({{0, 0, 1, 0, 0, 1}, {1, 0, 1, 1, 0, 1}, {2, 0, 1, 2, 0, 3}}, representation),
                 {0.5, 2.5, 3.5, 4.5, 5.5, -1}, {0.462117, 0.986614, 0.998178});
}

TEST_F(CodeGenerationTest, ContinuousSigmoid)
{
    const std::shared_ptr<Representations::LGP> representation = makeLGP(3);
    representation->addOutputFunction(std::make_unique<ActivationFunctions::Sigmoid<double>>(representation->getDimensionFlow().getOutputDimension()));
    checkNumbers(makeProgram({{0, 0, 1, 2, 0, 5}, {1, 0, 1, 3, 0, 5}, {2, 0, 1, 4, 0, 5}}, representation),
                 {5.5, 12.5, 3.5, 4.5, 5.5, -1, 5, 6}, {0.970688, 0.989013, 0.995930});
}

TEST_F(CodeGenerationTest, ContinuousWithoutActivation)
{
    checkNumbers(makeProgram({{0, 0, 1, 2, 0, 5}, {1, 0, 1, 3, 0, 5}, {2, 0, 1, 4, 0, 5}}, makeLGP(3)),
                 {5.5, 12.5, 0.5, 4.5, -1.5, -1, 5, 6}, {0.5, 4.5, -1.5});
}

// ---- The trained TPG of the former tests, converted to the current .dot files.

TEST_F(CodeGenerationTest, TicTacToeBestTPG)
{
    Instructions::Set ticTacToeSet;
    using Binary = Instructions::LambdaInstruction<double, double, double>;
    using Unary = Instructions::LambdaInstruction<double, double>;
    ticTacToeSet.add(std::make_shared<Binary>([](double a, double b) { return a - b; }, "$0 = $1 - $2;"));
    ticTacToeSet.add(std::make_shared<Binary>([](double a, double b) { return a + b; }, "$0 = $1 + $2;"));
    ticTacToeSet.add(std::make_shared<Binary>([](double a, double b) { return std::max(a, b); }, "$0 = (($1) < ($2)) ? ($2) : ($1);"));
    ticTacToeSet.add(std::make_shared<Binary>([](double a, double b) { return b != 0.0 ? std::fmod(a, b) : DBL_MIN; }, "$0 = (($2) != 0.0) ? fmod($1, $2) : DBL_MIN;"));
    ticTacToeSet.add(std::make_shared<Unary>([](double a) { return (a == -1.0) ? 10.0 : 0.0; }, "$0 = ($1) == -1.0 ? 10.0 : 0.0;"));
    ticTacToeSet.add(std::make_shared<Unary>([](double a) { return (a == 0.0) ? 10.0 : 0.0; }, "$0 = ($1) == 0.0 ? 10.0 : 0.0;"));
    ticTacToeSet.add(std::make_shared<Unary>([](double a) { return (a == 1.0) ? 10.0 : 0.0; }, "$0 = ($1) == 1.0 ? 10.0 : 0.0;"));
    ticTacToeSet.add(std::make_shared<Unary>([](double a) { return (a >= 15.0) ? 10.0 : 0.0; }, "$0 = ($1) >= 15.0 ? 10.0 : 0.0;"));
    ticTacToeSet.add(std::make_shared<Binary>([](double a, double b) { return a < b ? -a : a; }, "$0 = ($1) < ($2) ? -1*($1) : ($1);"));

    const std::vector<Dimensions::Requirement> board{Dimensions::Requirement(Data::DataType::type<double>({9}))};
    const std::vector<std::shared_ptr<Individual>> population = File::PopulationDotImporter::importFromFile(TESTS_DAT_PATH "ticTacToeTPG.dot", {
        std::make_shared<Representations::LGP>(board, Data::DataType::type<double>({8}), ticTacToeSet, Data::DataType::type<double>({1}), 1, 50),
        std::make_shared<Representations::TPG>(board, 9, 1, 50)});
    ASSERT_EQ(population.size(), 1U);

    // The empty board, with the action expected by the former test, then random boards.
    std::vector<std::vector<Data::DataValue>> samples(1);
    samples.back().push_back(Data::DataValue::array1d(std::vector<double>(9, -1.0)));
    EXPECT_EQ(population.front()->execute(samples.back()).getScalar<size_t>(), 7U);
    RNG::RNG rng;
    for(size_t idx = 0; idx < 200; idx++) {
        std::vector<double> cells;
        for(size_t idxCell = 0; idxCell < 9; idxCell++) {
            cells.push_back(rng.getInt32(-1, 1));
        }
        samples.emplace_back();
        samples.back().push_back(Data::DataValue::array1d(cells));
    }
    checkCode(population.front(), samples);
}

TEST_F(CodeGenerationTest, StickGameBestTPG)
{
    // Instructions on integers and doubles, with two inputs.
    Instructions::Set stickGameSet;
    using Binary = Instructions::LambdaInstruction<double, double, double>;
    stickGameSet.add(std::make_shared<Binary>([](double a, double b) { return b != 0.0 ? std::fmod(a, b) : DBL_MIN; }, "$0 = (($2) != 0.0) ? fmod($1, $2) : DBL_MIN;"));
    stickGameSet.add(std::make_shared<Instructions::LambdaInstruction<double, int, int>>([](int a, int b) { return (double)a - (double)b; }, "$0 = (double)($1) - (double)($2);"));
    stickGameSet.add(std::make_shared<Binary>([](double a, double b) { return a + b; }, "$0 = $1 + $2;"));
    stickGameSet.add(std::make_shared<Instructions::LambdaInstruction<double, int>>([](int a) { return (double)a; }, "$0 = (double)($1);"));
    stickGameSet.add(std::make_shared<Binary>([](double a, double b) { return std::max(a, b); }, "$0 = (($1) < ($2)) ? ($2) : ($1);"));
    stickGameSet.add(std::make_shared<Instructions::LambdaInstruction<double, double>>([](double a) { return (a == 0.0) ? 10.0 : 0.0; }, "$0 = ($1 == 0.0) ? 10.0 : 0.0;"));

    const std::vector<Dimensions::Requirement> inputs{Dimensions::Requirement(Data::DataType::type<int>({3})), Dimensions::Requirement(Data::DataType::type<int>({1}))};
    const std::vector<std::shared_ptr<Individual>> population = File::PopulationDotImporter::importFromFile(TESTS_DAT_PATH "stickGameTPG.dot", {
        std::make_shared<Representations::LGP>(inputs, Data::DataType::type<double>({8}), stickGameSet, Data::DataType::type<double>({1}), 1, 50),
        std::make_shared<Representations::TPG>(inputs, 3, 1, 50)});
    ASSERT_EQ(population.size(), 1U);

    // Every state of the game.
    std::vector<std::vector<Data::DataValue>> samples;
    for(int remainingSticks = 0; remainingSticks <= 21; remainingSticks++) {
        samples.emplace_back();
        samples.back().push_back(Data::DataValue::array1d(std::vector<int>{1, 2, 3}));
        samples.back().push_back(Data::DataValue::array1d(std::vector<int>{remainingSticks}));
    }
    checkCode(population.front(), samples);
}

// ---- The programs (programGenerationEngineTest), and what is new.

TEST_F(CodeGenerationTest, ProgramText)
{
    // The third line is an intron: it is not written.
    const std::shared_ptr<const Individual> program = makeProgram({{1, 0, 0, 5, 1, 25 % 8}, {0, 1, 0, 1, 1, 1}, {5, 1, 0, 3, 1, 0}});
    const std::string name = "LGP_" + std::to_string(program->getIndividualID());
    EXPECT_EQ(File::CodeGeneration::functionName(*program), name);

    // The start of the files is a comment with the date.
    std::map<std::string, std::string> files = File::CodeGeneration::generateFiles(program);
    ASSERT_EQ(files.size(), 4U);
    for(std::pair<const std::string, std::string>& file: files) {
        file.second = file.second.substr(file.second.find("*/\n\n") + 4);
    }
    EXPECT_EQ(files.at("LGP.c"), "#include <float.h>\n#include <math.h>\n#include <stdbool.h>\n#include <stddef.h>\n\n#include \"LGP.h\"\n\n"
        "void " + name + "(const double* in1, double* output)\n{\n"
        "\tdouble reg[8] = {0};\n"
        "\t{\n\t\tconst double op1 = reg[5];\n\t\tconst double op2 = in1[1];\n\t\treg[1] = op1 + op2;\n\t}\n"
        "\t{\n\t\tconst double op1 = reg[1];\n\t\tconst double op2 = in1[1];\n\t\treg[0] = op1 - op2;\n\t}\n"
        "\toutput[0] = reg[0];\n}\n");
    const std::string start = "#pragma once\n\n#include <stdbool.h>\n#include <stddef.h>\n\n#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";
    EXPECT_EQ(files.at("LGP.h"), start + "/*\n * Used by: inference_" + name + "\n */\nvoid " + name + "(const double* in1, double* output);\n\n#ifdef __cplusplus\n}\n#endif\n");
    EXPECT_EQ(files.at("inference.c"), "#include \"inference.h\"\n#include \"LGP.h\"\n\n"
        "void inference(const double* in1, double* output)\n{\n\tinference_" + name + "(in1, output);\n}\n\n"
        "void inference_" + name + "(const double* in1, double* output)\n{\n\t" + name + "(in1, output);\n}\n");
    EXPECT_EQ(count(files.at("inference.h"), "void inference"), 2U) << files.at("inference.h");
    EXPECT_NE(files.at("inference.h").find(" * in1: 8 element(s)"), std::string::npos) << files.at("inference.h");
}

TEST_F(CodeGenerationTest, OrderAndLinks)
{
    // The root is created last, but it is written first: root, then its sub-team, then the sub-team of this one.
    const std::shared_ptr<const Individual> sharedBid = makeBid(0);
    const std::shared_ptr<const Individual> lastBid = makeBid(1);
    const std::shared_ptr<const Individual> last = makeTeam(makeEdge(lastBid, action(0)));
    const std::shared_ptr<const Individual> middle = makeTeam(makeEdge(sharedBid, team(last)));
    const std::shared_ptr<const Individual> rootBid = makeBid(2);
    const std::shared_ptr<const Individual> root = makeTeam(makeEdge(rootBid, team(middle)), makeEdge(sharedBid, action(1)));
    const auto name = [](const std::shared_ptr<const Individual>& individual) { return File::CodeGeneration::functionName(*individual); };

    const std::map<std::string, std::string> files = File::CodeGeneration::generateFiles(root);
    for(const std::string& extension: {".h", ".c"}) {
        const std::string& teams = files.at("TPG" + extension);
        const std::string& programs = files.at("LGP" + extension);
        EXPECT_LT(teams.find("void " + name(root) + "("), teams.find("void " + name(middle) + "(")) << teams;
        EXPECT_LT(teams.find("void " + name(middle) + "("), teams.find("void " + name(last) + "(")) << teams;
        EXPECT_LT(programs.find("void " + name(sharedBid) + "("), programs.find("void " + name(lastBid) + "(")) << programs;
        EXPECT_LT(programs.find("void " + name(rootBid) + "("), programs.find("void " + name(lastBid) + "(")) << programs;
        EXPECT_NE(programs.find("void " + name(lastBid) + "("), std::string::npos) << programs;
    }

    // The links are given in the headers.
    EXPECT_NE(files.at("TPG.h").find("/*\n * Uses: " + name(sharedBid) + ", " + name(last) + "\n * Used by: " + name(root) + "\n */\nvoid " + name(middle) + "("), std::string::npos)
        << files.at("TPG.h");
    EXPECT_NE(files.at("LGP.h").find("/*\n * Used by: " + name(root) + ", " + name(middle) + "\n */\nvoid " + name(sharedBid) + "("), std::string::npos) << files.at("LGP.h");
    EXPECT_NE(files.at("TPG.c").find("#include \"TPG.h\"\n#include \"LGP.h\"\n"), std::string::npos) << files.at("TPG.c");
}

TEST_F(CodeGenerationTest, NamesOfTheFiles)
{
    // Names which only differ by their case, or used by the files of the inference, are refused: some systems do not distinguish these files.
    const auto makeNamed = [this](const std::string& name) {
        return makeProgram({{0, 0, 1, 0, 1, 1}}, std::make_shared<Representations::LGP>(std::vector<Dimensions::Requirement>{input}, Data::DataType::type<double>({8}), set,
                                                                                    Data::DataType::type<double>({1}), 1, 10, name));
    };
    const std::vector<std::shared_ptr<const Individual>> sameNames{makeNamed("Prog"), makeNamed("prog")};
    EXPECT_THROW(File::CodeGeneration::generateFiles(sameNames), std::runtime_error);
    EXPECT_THROW(File::CodeGeneration::generateFiles(makeNamed("inference")), std::runtime_error);

    const std::vector<std::shared_ptr<const Individual>> individuals{makeNamed("Prog"), makeNamed("Other"), makeNamed("Prog")};
    const std::map<std::string, std::string> files = File::CodeGeneration::generateFiles(individuals);
    for(const std::string& name: {"inference.c", "Prog.c", "Other.c", "inference.h", "Prog.h", "Other.h"}) {
        EXPECT_EQ(files.count(name), 1U) << name;
    }
    EXPECT_EQ(files.size(), 6U);
    std::vector<std::vector<Data::DataValue>> samples;
    samples.push_back(makeInput({1, 2}));
    checkCode(individuals, samples);
}

TEST_F(CodeGenerationTest, SeveralIndividuals)
{
    // Two teams sharing a bid and a team, which is exported too, and a program: the outputs have different types.
    const std::shared_ptr<const Individual> sharedBid = makeBid(0);
    const std::shared_ptr<const Individual> sharedTeam = makeTeam(makeEdge(makeBid(1), action(0)), makeEdge(makeBid(2), action(1)));
    const std::shared_ptr<const Individual> first = makeTeam(makeEdge(sharedBid, team(sharedTeam)), makeEdge(makeBid(3), action(2)));
    const std::shared_ptr<const Individual> second = makeTeam(makeEdge(sharedBid, action(3)), makeEdge(makeBid(4), team(sharedTeam)));
    const std::shared_ptr<const Individual> program = makeProgram({{0, 1, 1, 5, 1, 6}});
    const std::vector<std::shared_ptr<const Individual>> individuals{second, first, sharedTeam, program};
    std::vector<std::vector<Data::DataValue>> samples;
    samples.push_back(makeInput({5, 1, 2, 0, 0, 7, 3}));
    samples.push_back(makeInput({0, 2, 1, 4, 3, 1, 1}));
    samples.push_back(makeInput({1, 2, 1, 0, 6}));
    samples.push_back(makeInput({1, 1, 2, 3, 0}));
    checkCode(individuals, samples);

    // The function of the TPG is written once for all the teams.
    EXPECT_EQ(count(allText(individuals), "static int bestProgram("), 1U);
    EXPECT_EQ(count(allText(individuals), "switch (bestProgram(scores, 2))"), 3U);

    // The shared individuals are written once. Each exported one has its function, and there is no "inference".
    const std::string text = allText(individuals);
    EXPECT_EQ(count(text, "\nvoid " + File::CodeGeneration::functionName(*sharedBid) + "("), 2U) << "Declared, then defined";
    EXPECT_EQ(count(text, "\nvoid " + File::CodeGeneration::functionName(*sharedTeam) + "("), 2U);
    EXPECT_EQ(count(text, "\nvoid inference_"), 8U);
    EXPECT_EQ(count(text, "void inference("), 0U);

    // An individual given twice is a single individual.
    const std::string twice = File::CodeGeneration::generateFiles(std::vector<std::shared_ptr<const Individual>>{program, program}).at("inference.c");
    const std::string once = File::CodeGeneration::generateFiles(program).at("inference.c");
    EXPECT_EQ(twice.substr(twice.find("#include")), once.substr(once.find("#include")));
}

TEST_F(CodeGenerationTest, Errors)
{
    const std::string path = (folder / "failed").string();

    // An instruction without print template.
    set.add(std::make_shared<Instructions::AddPrimitiveType<double>>());
    const std::shared_ptr<const Individual> notPrintable = makeProgram({{0, 2, 1, 0, 1, 1}}, makeLGP(1));
    ASSERT_TRUE(notPrintable->isValid());
    EXPECT_THROW(File::CodeGeneration::exportToFolder(path, notPrintable), std::runtime_error);
    EXPECT_FALSE(std::filesystem::exists(path)) << "Nothing is written if the code cannot be generated";
    EXPECT_NO_THROW(File::CodeGeneration::generateFiles(makeProgram({{5, 2, 1, 0, 1, 1}}, makeLGP(1)))) << "The instruction is an intron";

    // An output function, and a representation, without C code.
    const std::shared_ptr<Representations::LGP> withFunction = makeLGP(1);
    withFunction->addOutputFunction(std::make_unique<NoCodeFunction>(withFunction->getDimensionFlow().getOutputDimension()));
    EXPECT_THROW(File::CodeGeneration::generateFiles(makeProgram({{0, 0, 1, 0, 1, 1}}, withFunction)), std::runtime_error);
    EXPECT_THROW(File::CodeGeneration::generateFiles(std::make_shared<Individual>(std::make_shared<Representations::FakeRepresentation>())), std::runtime_error);

    // Individuals that cannot be executed, then a folder that cannot be created: a file has its name.
    EXPECT_THROW(File::CodeGeneration::generateFiles(std::shared_ptr<const Individual>()), std::runtime_error);
    EXPECT_THROW(File::CodeGeneration::generateFiles(std::vector<std::shared_ptr<const Individual>>()), std::runtime_error);
    EXPECT_THROW(File::CodeGeneration::generateFiles(std::vector<std::shared_ptr<const Individual>>{makeBid(0), nullptr}), std::runtime_error);
    EXPECT_THROW(File::CodeGeneration::generateFiles(std::make_shared<Individual>(lgp)), std::runtime_error);
    std::ofstream(folder / "file") << "A file";
    EXPECT_THROW(File::CodeGeneration::exportToFolder((folder / "file").string(), makeBid(0)), std::runtime_error);
    EXPECT_NO_THROW(File::CodeGeneration::exportToFolder((folder / "new" / "folder").string(), makeBid(0)));
    EXPECT_TRUE(std::filesystem::exists(folder / "new" / "folder" / "inference.h"));
}

TEST_F(CodeGenerationTest, PrintTemplates)
{
    const Instructions::LambdaInstruction<double, double, double> instruction([](double a, double b) { return a + b; }, "$0 = $1 * $1 + $2; // $ $10");
    EXPECT_THROW(instruction.generateCode("r", {"a", "b"}), std::runtime_error) << "There is no tenth operand";
    EXPECT_EQ(instruction.generateCode("r", {"a", "b", "", "", "", "", "", "", "", "j"}), "r = a * a + b; // $ j");
    EXPECT_THROW(Instructions::AddPrimitiveType<double>().generateCode("r", {"a", "b"}), std::runtime_error);
}

TEST_F(CodeGenerationTest, NumbersInC)
{
    // The numbers are written with all their digits, and must be finite.
    const std::shared_ptr<Representations::LGP> representation = makeLGP(1);
    representation->addOutputFunction(std::make_unique<ActivationFunctions::ReplaceNaN<double>>(representation->getDimensionFlow().getOutputDimension(), 0.1 + 0.2));
    EXPECT_NE(allText({makeProgram({{0, 0, 1, 0, 1, 1}}, representation)}).find("? 0.30000000000000004 : in[i]"), std::string::npos);
    for(const double replacement: {(double)NAN, (double)INFINITY}) {
        const std::shared_ptr<Representations::LGP> notFinite = makeLGP(1);
        notFinite->addOutputFunction(std::make_unique<ActivationFunctions::ReplaceNaN<double>>(notFinite->getDimensionFlow().getOutputDimension(), replacement));
        EXPECT_THROW(File::CodeGeneration::generateFiles(makeProgram({{0, 0, 1, 0, 1, 1}}, notFinite)), std::runtime_error);
    }
}

TEST_F(CodeGenerationTest, ActivationFunctions)
{
    // One representation per list of functions, with 6 output registers seen as a matrix by the partial sums.
    const Data::DataType matrix = Data::DataType::type<double>({2, 3});
    const std::vector<std::shared_ptr<Representations::LGP>> representations = [&]() {
        std::vector<std::shared_ptr<Representations::LGP>> list;
        for(size_t idx = 0; idx < 5; idx++) {
            list.push_back(std::make_shared<Representations::LGP>(std::vector<Dimensions::Requirement>{input}, matrix, set, matrix, 1, 10));
        }
        return list;
    }();
    using namespace ActivationFunctions;
    const Dimensions::Requirement output = representations.front()->getDimensionFlow().getOutputDimension();
    representations.at(0)->addOutputFunction(std::make_unique<ArgMax<double>>(output));
    representations.at(1)->addOutputFunction(std::make_unique<ReplaceNaN<double>>(output, 0.1));
    representations.at(2)->addOutputFunction(std::make_unique<Sum<double>>(output));
    representations.at(3)->addOutputFunction(std::make_unique<Sum<double>>(output, std::vector<size_t>{0}));
    // Several functions, one after the other.
    representations.at(4)->addOutputFunction(std::make_unique<Tanh<double>>(output));
    representations.at(4)->addOutputFunction(std::make_unique<Sum<double>>(representations.at(4)->getDimensionFlow().getOutputDimension(), std::vector<size_t>{1}));
    representations.at(4)->addOutputFunction(std::make_unique<Sigmoid<double>>(representations.at(4)->getDimensionFlow().getOutputDimension()));

    const Lines lines{{0, 0, 1, 0, 1, 1}, {1, 1, 1, 2, 1, 3}, {2, 0, 1, 4, 0, 3}, {3, 1, 0, 0, 1, 5}, {4, 0, 0, 1, 0, 2}, {5, 1, 1, 6, 1, 7}};
    for(const std::shared_ptr<Representations::LGP>& representation: representations) {
        std::vector<std::vector<Data::DataValue>> samples;
        samples.push_back(makeInput({1.5, -2.0, 0.3, 4.0, -1.0, 2.5, 0.0, 3.0}));
        samples.push_back(makeInput({-1.5, 2.0, NAN, 0.4, 1000.0, 2.5, INFINITY, 3.0}));
        samples.push_back(makeInput({}));
        checkCode(makeProgram(lines, representation), samples);
    }
}

TEST_F(CodeGenerationTest, SharedActivationFunctions)
{
    using namespace ActivationFunctions;
    // Two representations with the same functions, one with another replacement, and one with another size.
    const auto makeWithFunctions = [this](size_t nbOutputs, double replacement) {
        const std::shared_ptr<Representations::LGP> representation = makeLGP(nbOutputs);
        const Dimensions::Requirement output = representation->getDimensionFlow().getOutputDimension();
        representation->addOutputFunction(std::make_unique<ReplaceNaN<double>>(output, replacement));
        representation->addOutputFunction(std::make_unique<Tanh<double>>(output));
        return representation;
    };
    const std::shared_ptr<Representations::LGP> first = makeWithFunctions(1, 0.0);
    const Lines lines{{0, 0, 1, 0, 1, 1}};
    std::vector<std::shared_ptr<const Individual>> individuals{makeProgram(lines, first), makeProgram({{0, 1, 1, 0, 1, 1}}, first), makeProgram(lines, makeWithFunctions(1, 0.0))};

    // Each function is written once, and called by the three programs.
    std::string text = allText(individuals);
    EXPECT_EQ(count(text, "static void ReplaceNaN"), 1U) << text;
    EXPECT_EQ(count(text, "static void TanH"), 1U) << text;
    EXPECT_EQ(count(text, "\tReplaceNaN(values0, values1);\n\tTanH(values1, output);\n"), 3U) << text;

    // Another replacement only changes the first function, another size changes both.
    individuals.push_back(makeProgram(lines, makeWithFunctions(1, 0.5)));
    individuals.push_back(makeProgram(lines, makeWithFunctions(2, 0.0)));
    text = allText(individuals);
    EXPECT_EQ(count(text, "static void ReplaceNaN"), 3U) << text;
    EXPECT_EQ(count(text, "static void ReplaceNaN_2("), 1U) << text;
    EXPECT_EQ(count(text, "static void ReplaceNaN_3("), 1U) << text;
    EXPECT_EQ(count(text, "static void TanH"), 2U) << text;

    std::vector<std::vector<Data::DataValue>> samples;
    samples.push_back(makeInput({0.5, 0.2}));
    samples.push_back(makeInput({NAN, 1.0}));
    checkCode(individuals, samples);

    // A TPG whose programs use these functions.
    checkCode(makeTeam(makeEdge(individuals.at(0), action(0)), makeEdge(individuals.at(1), action(1))), samples);
}

TEST_F(CodeGenerationTest, RandomPrograms)
{
    // Every kind of operand (numbers, arrays, windows of a matrix, integers, floats) and of output, and weights.
    Instructions::Set mixedSet;
    mixedSet.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) { return a - 0.5 * b; }, "$0 = $1 - 0.5 * $2;"));
    mixedSet.add(std::make_shared<Instructions::LambdaInstruction<double, const double[3]>>([](const double a[3]) { return a[0] - a[2]; }, "$0 = $1[0] - $1[2];"));
    mixedSet.add(std::make_shared<Instructions::LambdaInstruction<double, const double[2][2]>>([](const double a[2][2]) { return a[0][1] - a[1][0]; }, "$0 = $1[0][1] - $1[1][0];"));
    mixedSet.add(std::make_shared<Instructions::LambdaInstruction<double, int, float>>([](int a, float b) { return (double)a * (double)b; }, "$0 = (double)$1 * (double)$2;"));
    mixedSet.add(std::make_shared<Instructions::LambdaInstruction<double[2], const double[2], double>>(
        [](const double a[2], double b) { return Data::DataValue::array1d(std::vector<double>{a[1], std::cos(b)}); }, "$0[0] = $1[1]; $0[1] = cos($2);"));

    const std::vector<Dimensions::Requirement> inputs{Dimensions::Requirement(Data::DataType::type<double>({4, 5})), Dimensions::Requirement(Data::DataType::type<int>({3})),
                                                      Dimensions::Requirement(Data::DataType::type<float>())};
    RNG::RNG rng;
    std::vector<std::vector<Data::DataValue>> samples;
    for(size_t idx = 0; idx < 20; idx++) {
        std::vector<double> cells;
        for(size_t idxCell = 0; idxCell < 20; idxCell++) {
            cells.push_back(rng.getDouble(-3.0, 3.0));
        }
        samples.emplace_back();
        samples.back().push_back(Data::DataValue::array(cells, Data::DataType::type<double>({4, 5})));
        samples.back().push_back(Data::DataValue::array1d(std::vector<int>{rng.getInt32(-9, 9), rng.getInt32(-9, 9), rng.getInt32(-9, 9)}));
        samples.back().push_back(Data::DataValue::scalar<float>(static_cast<float>(rng.getDouble(-1.0, 1.0))));
    }

    // Registers in one dimension, then in two. All of them are returned, so that few instructions are introns.
    const Mutation::PointMutator mutator(1.0);
    for(const Data::DataType& registers: {Data::DataType::type<double>({9}), Data::DataType::type<double>({3, 3})}) {
        const std::shared_ptr<Representations::LGP> representation
            = std::make_shared<Representations::LGP>(inputs, registers, mixedSet, registers, 60, 60, "MixedLGP", "#922DB4", 4);
        const std::unique_ptr<GraphBased::GenotypeGenerator> generator = representation->getGenotypeConstraint().makeGenerator();
        for(size_t idx = 0; idx < 3; idx++) {
            checkCode(std::make_shared<Individual>(representation, mutator.initRandomGenotype(*generator, rng)), samples);
        }
    }
}

TEST_F(CodeGenerationTest, IntronsOfATeam)
{
    // The first edge is an intron: it does not bid, and its program is not written.
    const std::shared_ptr<const Individual> ignored = makeBid(0);
    std::unique_ptr<GraphBased::GPNode> intron = makeEdge(ignored, action(0));
    intron->setIsIntron(true);
    const std::shared_ptr<const Individual> root = makeTeam(std::move(intron), makeEdge(makeBid(1), action(1)), makeEdge(makeBid(2), action(2)));
    EXPECT_EQ(allText({root}).find(File::CodeGeneration::functionName(*ignored)), std::string::npos);
    // NaN is the lowest bid.
    checkActions(root, {{1, {9.0, 2.0, 1.0}}, {2, {9.0, 1.0, 2.0}}, {2, {9.0, NAN, -5.0}}, {2, {9.0, NAN, NAN}}});
}
