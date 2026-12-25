#include <filesystem>
#include <gtest/gtest.h>
#include <sstream>

#include "evaluation/evaluate.h"
#include "evaluation/reinforcementProblem.h"
#include "evolution/evolutionData.h"
#include "evolution/originTPGEvolutionConfig.h"
#include "fitnessAssignment/defaultAssigner.h"
#include "generators/listUniformGenerator.h"
#include "generators/multiGenerator.h"
#include "generators/numericUniformGenerator.h"
#include "metrics/rewardsMetric.h"
#include "file/populationDotExporter.h"
#include "file/populationDotImporter.h"
#include "instructions/lambdaInstruction.h"
#include "instructions/set.h"
#include "learn/fakeRepresentation.h"
#include "learn/stickGameWithOpponent.h"
#include "mutation/pointMutator.h"
#include "representations/LGP.h"
#include "representations/TPG.h"
#include "util/counterReset.h"
#include "util/individualUtils.h"

class PopulationDotImporterTest : public ::testing::Test
{
  protected:
    Instructions::Set set;
    std::shared_ptr<Representations::LGP> lgpRep;
    std::shared_ptr<Representations::TPG> tpgRep;
    std::vector<std::shared_ptr<const Representations::Representation>> representations;

    // Roots of the exported population: vertices pointing to members, some of them also to other vertices.
    std::vector<std::shared_ptr<const Individual>> roots;

    virtual void SetUp()
    {
        CounterReset::counterReset();
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) -> double { return a + b; }));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>([](double a, double b) -> double { return a - b; }));
        std::shared_ptr<Evaluation::ReinforcementEnvironment> le = std::make_shared<StickGameWithOpponent>();
        lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 5, 20);
        tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 5);
        representations = {lgpRep, tpgRep};

        RNG::RNG rng;
        rng.setSeed(0);
        Mutation::PointMutator mutator(0.5, 0.5, 0.5);
        const std::vector<std::shared_ptr<Individual>> members = Mutation::initIndividuals(mutator, lgpRep, *lgpRep->getGenotypeConstraint().makeGenerator(), 6, rng);
        const std::vector<std::shared_ptr<const Individual>> constMembers(members.begin(), members.end());
        const std::pair<size_t, size_t> range = tpgRep->getGenotypeConstraint().getRangeAt(0);

        // Vertices bidding with the members for actions.
        GraphBased::NodeGenerator actionNodes;
        actionNodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(constMembers));
        actionNodes.addGenerator(Generators::NumericUniformGenerator<size_t>(0, tpgRep->getNbActions() - 1));
        const std::vector<std::shared_ptr<Individual>> vertices = Mutation::initIndividuals(mutator, tpgRep, GraphBased::GenotypeGenerator(actionNodes, range), 3, rng);
        const std::vector<std::shared_ptr<const Individual>> constVertices(vertices.begin(), vertices.end());

        // Vertices bidding with the members for actions or, sometimes, for the first vertices.
        GraphBased::NodeGenerator tangledNodes;
        tangledNodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(constMembers));
        Generators::MultiGenerator destination;
        destination.addGenerator(Generators::NumericUniformGenerator<size_t>(0, tpgRep->getNbActions() - 1), 0.999);
        destination.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(constVertices), 0.001);
        tangledNodes.addGenerator(destination);
        const std::vector<std::shared_ptr<Individual>> tangled = Mutation::initIndividuals(mutator, tpgRep, GraphBased::GenotypeGenerator(tangledNodes, range), 3, rng);
        roots.assign(vertices.begin(), vertices.end());
        roots.insert(roots.end(), tangled.begin(), tangled.end());
    }

    // Check that an imported individual is the same as the original one: same representation, same values, same introns,
    // and the individuals it references are the same too.
    static void expectSameIndividual(const Individual& original, const Individual& imported)
    {
        ASSERT_EQ(&original.getRepresentation(), &imported.getRepresentation());
        const GraphBased::Genotype& originalGenotype = original.getGenotype();
        const GraphBased::Genotype& importedGenotype = imported.getGenotype();
        ASSERT_EQ(originalGenotype.getSize(), importedGenotype.getSize());
        for(size_t idxGroup = 0; idxGroup < originalGenotype.getSize(); idxGroup++) {
            const GraphBased::NodeGroup& originalGroup = originalGenotype.getNodeGroup(idxGroup);
            const GraphBased::NodeGroup& importedGroup = importedGenotype.getNodeGroup(idxGroup);
            ASSERT_EQ(originalGroup.getSize(), importedGroup.getSize());
            for(size_t idxNode = 0; idxNode < originalGroup.getSize(); idxNode++) {
                const GraphBased::GPNode& originalNode = originalGroup.getNode(idxNode);
                const GraphBased::GPNode& importedNode = importedGroup.getNode(idxNode);
                EXPECT_EQ(originalNode.getIsIntron(), importedNode.getIsIntron());
                ASSERT_EQ(originalNode.getSize(), importedNode.getSize());
                for(size_t idxValue = 0; idxValue < originalNode.getSize(); idxValue++) {
                    const Data::DataValue& originalValue = originalNode.getValue(idxValue);
                    const Data::DataValue& importedValue = importedNode.getValue(idxValue);
                    if(originalValue.getElementType() == typeid(std::shared_ptr<const Individual>)) {
                        ASSERT_EQ(importedValue.getElementType(), typeid(std::shared_ptr<const Individual>));
                        expectSameIndividual(*originalValue.getScalar<std::shared_ptr<const Individual>>(), *importedValue.getScalar<std::shared_ptr<const Individual>>());
                    } else {
                        EXPECT_EQ(originalValue, importedValue);
                    }
                }
            }
        }
    }

    // A TPG evolution on the stick game, its members being the LGP of the test.
    std::shared_ptr<Evolution::Module> buildTPGEvolution(Evolution::OriginTPGEvolutionConfig& config) const
    {
        config.sizePopulation = 10;
        config.nbOffspring = 10;
        config.nbTrainingIterations = 1;
        config.nbThreads = 1;
        config.archiveSize = 10;
        // Without the protection of the aggregated teams, the graphs stay small and the test fast.
        config.protectAggregated = false;
        config.logOutput = nullptr;
        config.representation = tpgRep;
        config.memberRepresentation = lgpRep;
        config.problem = std::make_shared<Evaluation::ReinforcementProblem>(std::make_shared<StickGameWithOpponent>(), 4);
        return config.buildModule();
    }
};

TEST_F(PopulationDotImporterTest, roundTripWithIntrons)
{
    std::istringstream file(File::PopulationDotExporter::toString(roots, true));
    const std::vector<std::shared_ptr<Individual>> imported = File::PopulationDotImporter::read(file, representations);

    // The same roots, in the same order, with the same genotypes and the same graphs.
    ASSERT_EQ(imported.size(), roots.size());
    for(size_t idx = 0; idx < roots.size(); idx++) {
        expectSameIndividual(*roots.at(idx), *imported.at(idx));
    }

    // The new IDs keep the order of the IDs of the file.
    for(size_t idxA = 0; idxA < roots.size(); idxA++) {
        for(size_t idxB = 0; idxB < roots.size(); idxB++) {
            EXPECT_EQ(roots.at(idxA)->getIndividualID() < roots.at(idxB)->getIndividualID(),
                      imported.at(idxA)->getIndividualID() < imported.at(idxB)->getIndividualID());
        }
    }
}

TEST_F(PopulationDotImporterTest, roundTripWithoutIntrons)
{
    // By default the introns are not exported: the imported members only have the useful nodes, which are not introns.
    std::istringstream file(File::PopulationDotExporter::toString(roots));
    const std::vector<std::shared_ptr<Individual>> imported = File::PopulationDotImporter::read(file, representations);
    ASSERT_EQ(imported.size(), roots.size());

    const GraphBased::GPNode& originalNode = roots.at(0)->getGenotype().getNodeGroup(0).getNode(0);
    const GraphBased::GPNode& importedNode = imported.at(0)->getGenotype().getNodeGroup(0).getNode(0);
    const Individual& originalMember = *originalNode.getValue(0).getScalar<std::shared_ptr<const Individual>>();
    const Individual& importedMember = *importedNode.getValue(0).getScalar<std::shared_ptr<const Individual>>();
    size_t nbUseful = 0;
    const GraphBased::NodeGroup& originalLines = originalMember.getGenotype().getNodeGroup(0);
    for(size_t idx = 0; idx < originalLines.getSize(); idx++) {
        nbUseful += originalLines.getNode(idx).getIsIntron() ? 0 : 1;
    }
    const GraphBased::NodeGroup& importedLines = importedMember.getGenotype().getNodeGroup(0);
    EXPECT_EQ(importedLines.getSize(), nbUseful);
    for(size_t idx = 0; idx < importedLines.getSize(); idx++) {
        EXPECT_FALSE(importedLines.getNode(idx).getIsIntron());
    }
}

TEST_F(PopulationDotImporterTest, referencesToNewerIndividuals)
{
    // A vertex referencing members created after it (as the mutation of a vertex creates members) is valid once imported.
    std::shared_ptr<Individual> vertex = std::make_shared<Individual>(tpgRep);
    RNG::RNG rng;
    Mutation::PointMutator mutator(0.5, 0.5, 0.5);
    const std::vector<std::shared_ptr<Individual>> members = Mutation::initIndividuals(mutator, lgpRep, *lgpRep->getGenotypeConstraint().makeGenerator(), 2, rng);
    std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
    for(size_t idx = 0; idx < members.size(); idx++) {
        std::vector<Data::DataValue> values;
        values.push_back(Data::DataValue::scalar<std::shared_ptr<const Individual>>(members.at(idx)));
        values.push_back(Data::DataValue::scalar<size_t>(idx));
        group->addNode(std::make_unique<GraphBased::GPNode>(values));
    }
    vertex->setGenotype(GraphBased::Genotype::singleGroupGenotype(std::move(group)));
    ASSERT_TRUE(vertex->isValid());
    ASSERT_LT(vertex->getIndividualID(), members.at(0)->getIndividualID());

    std::istringstream file(File::PopulationDotExporter::toString(std::vector<std::shared_ptr<const Individual>>{vertex}, true));
    const std::vector<std::shared_ptr<Individual>> imported = File::PopulationDotImporter::read(file, representations);
    ASSERT_EQ(imported.size(), 1U);
    EXPECT_TRUE(imported.at(0)->isValid());
    expectSameIndividual(*vertex, *imported.at(0));
}

TEST_F(PopulationDotImporterTest, importToData)
{
    const std::string path = (std::filesystem::temp_directory_path() / "gegelati_import_test.dot").string();
    File::PopulationDotExporter::exportToFile(path, roots, true);

    Evolution::EvolutionData data;
    File::PopulationDotImporter::importToData(path, representations, data, "Population");
    ASSERT_TRUE(data.has("Population"));
    EXPECT_EQ(data.get<std::vector<std::shared_ptr<Individual>>>("Population")->size(), roots.size());
    std::filesystem::remove(path);

    EXPECT_THROW(File::PopulationDotImporter::importFromFile(path, representations), std::runtime_error) << "The file does not exist anymore";
}

TEST_F(PopulationDotImporterTest, unknownRepresentation)
{
    std::istringstream file(File::PopulationDotExporter::toString(roots));
    EXPECT_THROW(File::PopulationDotImporter::read(file, {tpgRep}), std::runtime_error) << "The members have no representation";
}

TEST_F(PopulationDotImporterTest, importIsDeterministic)
{
    // The same file imported twice, from the same state of the counters, gives the same individuals: same IDs and same genotypes.
    const std::string text = File::PopulationDotExporter::toString(roots, true);
    std::vector<std::string> exported;
    for(size_t idx = 0; idx < 2; idx++) {
        CounterReset::counterReset();
        std::istringstream file(text);
        const std::vector<std::shared_ptr<Individual>> imported = File::PopulationDotImporter::read(file, representations);
        std::string again = File::PopulationDotExporter::toString(std::vector<std::shared_ptr<const Individual>>(imported.begin(), imported.end()), true);
        again.erase(0, again.find("digraph")); // The header has the date of the export.
        exported.push_back(again);
    }
    EXPECT_EQ(exported.at(0), exported.at(1));
}

TEST_F(PopulationDotImporterTest, importedIndividualsBehaveTheSame)
{
    // The original and the imported roots play the same games and get the same rewards (the introns are exported, so that the members
    // keep the number of lines their representation requires).
    std::istringstream file(File::PopulationDotExporter::toString(roots, true));
    const std::vector<std::shared_ptr<Individual>> imported = File::PopulationDotImporter::read(file, representations);
    ASSERT_EQ(imported.size(), roots.size());
    for(size_t idx = 0; idx < roots.size(); idx++) {
        ASSERT_TRUE(roots.at(idx)->isValid()) << "original " << idx;
        ASSERT_TRUE(imported.at(idx)->isValid()) << "imported " << idx;
    }

    Evaluation::ReinforcementProblem problem(std::make_shared<StickGameWithOpponent>(), 4);
    std::shared_ptr<Metrics::MetricMapTemplate> metrics = std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::RewardsMetric>());
    FitnessAssignment::DefaultAssigner assigner(Metrics::RewardsMetric::staticHash());
    const std::map<uint64_t, double> originalFitness = assigner.assignFitness(Evaluation::evaluateIndividuals(roots, problem, metrics, 5, 0, Evaluation::Mode::TRAINING));
    const std::map<uint64_t, double> importedFitness = assigner.assignFitness(
        Evaluation::evaluateIndividuals(std::vector<std::shared_ptr<const Individual>>(imported.begin(), imported.end()), problem, metrics, 5, 0, Evaluation::Mode::TRAINING));
    for(size_t idx = 0; idx < roots.size(); idx++) {
        EXPECT_EQ(originalFitness.at(roots.at(idx)->getIndividualID()), importedFitness.at(imported.at(idx)->getIndividualID())) << idx;
    }
}

TEST_F(PopulationDotImporterTest, unknownValueType)
{
    // A value with a type that is neither a scalar type nor a representation is refused as such.
    std::string text = File::PopulationDotExporter::toString(roots, true);
    text.replace(text.find("st:"), 3, "fd:");
    std::istringstream file(text);
    try {
        File::PopulationDotImporter::read(file, representations);
        FAIL() << "The value has an unknown type";
    } catch(const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("unknown type"), std::string::npos) << error.what();
    }
}

TEST_F(PopulationDotImporterTest, evolutionContinuedAfterImport)
{
    // First evolution: 20 generations in a row.
    CounterReset::counterReset();
    Evolution::OriginTPGEvolutionConfig fullConfig;
    fullConfig.protectAggregated = true;
    std::shared_ptr<Evolution::Module> fullEvolution = buildTPGEvolution(fullConfig);
    Evolution::EvolutionData& fullData = fullEvolution->evolve(20, 7);

    // Second evolution: 10 generations, then the population is exported and imported back in place of the original one.
    CounterReset::counterReset();
    Evolution::OriginTPGEvolutionConfig cutConfig;
    cutConfig.protectAggregated = true;
    std::shared_ptr<Evolution::Module> cutEvolution = buildTPGEvolution(cutConfig);
    Evolution::EvolutionData& cutData = cutEvolution->evolve(10, 7);
    const std::vector<std::shared_ptr<Individual>>& exportedPopulation = *cutData.get<std::vector<std::shared_ptr<Individual>>>(cutConfig.names.population);
    std::istringstream file(File::PopulationDotExporter::toString(std::vector<std::shared_ptr<const Individual>>(exportedPopulation.begin(), exportedPopulation.end()), true));
    cutData.set(cutConfig.names.population, std::make_shared<std::vector<std::shared_ptr<Individual>>>(File::PopulationDotImporter::read(file, representations)));

    // The fitness of the population is by ID: the imported population is evaluated again, with the evaluations of the 10th generation.
    cutEvolution->find(cutConfig.names.concatCandidatesStep)->apply(cutData);
    cutEvolution->find(cutConfig.names.trainingEvaluationStep)->apply(cutData);
    cutEvolution->find(cutConfig.names.trainingFitnessStep)->apply(cutData);

    // Then the 10 next generations.
    cutEvolution->runGenerations(10);

    // Both evolutions end with the same population, with the same fitness, and the same state of the random number generator.
    const std::vector<std::shared_ptr<Individual>>& fullPopulation = *fullData.get<std::vector<std::shared_ptr<Individual>>>(fullConfig.names.population);
    const std::vector<std::shared_ptr<Individual>>& cutPopulation = *cutData.get<std::vector<std::shared_ptr<Individual>>>(cutConfig.names.population);
    const std::map<uint64_t, double>& fullFitness = *fullData.get<std::map<uint64_t, double>>(fullConfig.names.trainingFitness);
    const std::map<uint64_t, double>& cutFitness = *cutData.get<std::map<uint64_t, double>>(cutConfig.names.trainingFitness);
    ASSERT_EQ(fullPopulation.size(), cutPopulation.size());
    for(size_t idx = 0; idx < fullPopulation.size(); idx++) {
        expectSameIndividual(*fullPopulation.at(idx), *cutPopulation.at(idx));
        EXPECT_EQ(fullFitness.at(fullPopulation.at(idx)->getIndividualID()), cutFitness.at(cutPopulation.at(idx)->getIndividualID())) << idx;
    }
    EXPECT_EQ(fullData.rng.uniformSample<uint64_t>(0, UINT64_MAX), cutData.rng.uniformSample<uint64_t>(0, UINT64_MAX));
}

TEST_F(PopulationDotImporterTest, roundTripOfEveryScalarType)
{
    std::unique_ptr<GraphBased::GPNode> node = std::make_unique<GraphBased::GPNode>();
    node->addValue(Data::DataValue::scalar<int>(-3));
    node->addValue(Data::DataValue::scalar<double>(0.1));
    node->addValue(Data::DataValue::scalar<float>(0.1f));
    node->addValue(Data::DataValue::scalar<bool>(true));
    node->addValue(Data::DataValue::scalar<char>(','));
    node->addValue(Data::DataValue::scalar<signed char>(-5));
    node->addValue(Data::DataValue::scalar<unsigned char>(200));
    node->addValue(Data::DataValue::scalar<short>(-300));
    node->addValue(Data::DataValue::scalar<unsigned short>(60000));
    node->addValue(Data::DataValue::scalar<unsigned int>(4000000000U));
    node->addValue(Data::DataValue::scalar<long>(-70000L));
    node->addValue(Data::DataValue::scalar<unsigned long>(70000UL));
    node->addValue(Data::DataValue::scalar<long long>(-5000000000LL));
    node->addValue(Data::DataValue::scalar<unsigned long long>(5000000000ULL));
    auto fakeRep = std::make_shared<Representations::FakeRepresentation>();
    auto individual = std::make_shared<const Individual>(fakeRep, GraphBased::Genotype::singleNodeGenotype(std::move(node)));

    std::istringstream file(File::PopulationDotExporter::toString({individual}));
    const std::vector<std::shared_ptr<Individual>> imported = File::PopulationDotImporter::read(file, {fakeRep});
    ASSERT_EQ(imported.size(), 1U);
    expectSameIndividual(*individual, *imported.at(0));
}

TEST_F(PopulationDotImporterTest, membersOfIntronNodes)
{
    // A root referencing one member in an active node, and another one in an intron node.
    auto fakeRep = std::make_shared<Representations::FakeRepresentation>();
    std::vector<std::shared_ptr<const Individual>> members;
    for(int idx = 0; idx < 2; idx++) {
        std::unique_ptr<GraphBased::GPNode> memberNode = std::make_unique<GraphBased::GPNode>();
        memberNode->addValue(Data::DataValue::scalar<int>(idx));
        members.push_back(std::make_shared<const Individual>(fakeRep, GraphBased::Genotype::singleNodeGenotype(std::move(memberNode))));
    }
    std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
    for(int idx = 0; idx < 2; idx++) {
        std::unique_ptr<GraphBased::GPNode> node = std::make_unique<GraphBased::GPNode>();
        node->addValue(Data::DataValue::scalar<std::shared_ptr<const Individual>>(members.at(idx)));
        node->setIsIntron(idx == 1);
        group->addNode(std::move(node));
    }
    std::unique_ptr<GraphBased::Genotype> genotype = std::make_unique<GraphBased::Genotype>();
    genotype->addNodeGroup(std::move(group));
    auto root = std::make_shared<const Individual>(fakeRep, std::move(genotype));

    const std::string activeName = fakeRep->getName() + "_" + std::to_string(members.at(0)->getIndividualID());
    const std::string intronName = fakeRep->getName() + "_" + std::to_string(members.at(1)->getIndividualID());

    const std::string withoutIntrons = File::PopulationDotExporter::toString({root});
    EXPECT_NE(withoutIntrons.find(activeName + " ["), std::string::npos) << "The member of an active node is written";
    EXPECT_NE(withoutIntrons.find("-> " + activeName), std::string::npos) << "The edge toward the member of an active node is written";
    EXPECT_EQ(withoutIntrons.find(intronName), std::string::npos) << "Without the introns, the member of an intron node is not written";

    const std::string withIntrons = File::PopulationDotExporter::toString({root}, true);
    EXPECT_NE(withIntrons.find(intronName + " ["), std::string::npos) << "With the introns, the member of an intron node is written";
    EXPECT_NE(withIntrons.find("-> " + intronName), std::string::npos) << "With the introns, the edge toward it is written";

    EXPECT_EQ(Util::getMemberIndividuals(*root).size(), 2U);
    ASSERT_EQ(Util::getMemberIndividuals(*root, false).size(), 1U);
    EXPECT_EQ(Util::getMemberIndividuals(*root, false).at(0), members.at(0));
    EXPECT_EQ(Util::getAllMemberIndividuals({root}, false).size(), 1U);
}

TEST_F(PopulationDotImporterTest, individualsThatCannotBeExported)
{
    auto fakeRep = std::make_shared<Representations::FakeRepresentation>();
    auto withArray = std::make_shared<Individual>(fakeRep);
    auto withText = std::make_shared<Individual>(fakeRep);
    std::unique_ptr<GraphBased::GPNode> arrayNode = std::make_unique<GraphBased::GPNode>();
    arrayNode->addValue(Data::DataValue::zeros<int>({2}));
    withArray->setGenotype(GraphBased::Genotype::singleNodeGenotype(std::move(arrayNode)));
    std::unique_ptr<GraphBased::GPNode> textNode = std::make_unique<GraphBased::GPNode>();
    textNode->addValue(Data::DataValue::scalar<std::string>("text"));
    withText->setGenotype(GraphBased::Genotype::singleNodeGenotype(std::move(textNode)));

    EXPECT_THROW(File::PopulationDotExporter::toString({withArray}), std::runtime_error) << "Only the scalars are exported";
    EXPECT_THROW(File::PopulationDotExporter::toString({withText}), std::runtime_error) << "The type is not supported";

    const std::string path = (std::filesystem::temp_directory_path() / "gegelati_missing_folder" / "population.dot").string();
    EXPECT_THROW(File::PopulationDotExporter::exportToFile(path, roots), std::runtime_error) << "The folder does not exist";
}

TEST_F(PopulationDotImporterTest, invalidFiles)
{
    // The same file with one mistake each time, and the expected error.
    const std::string text = File::PopulationDotExporter::toString(roots, true);
    std::string notANumber = text;
    notANumber.replace(text.find("st:"), 3, "st:x");
    std::string noType = text;
    noType.replace(text.find("st:"), 3, "");
    std::string unknownIndividual = text;
    unknownIndividual.insert(text.find("{ rank= same ") + 13, "LGP_99999 ");
    const std::vector<std::pair<std::string, std::string>> invalidFiles{
        {notANumber, "cannot read the value"}, {noType, "has no type"}, {unknownIndividual, "is not in the file"}, {text + text, "two individuals have the ID"}};

    for(const auto& [invalidText, expectedError]: invalidFiles) {
        std::istringstream file(invalidText);
        try {
            File::PopulationDotImporter::read(file, representations);
            FAIL() << "Expected error: " << expectedError;
        } catch(const std::runtime_error& error) {
            EXPECT_NE(std::string(error.what()).find(expectedError), std::string::npos) << error.what();
        }
    }
}
