/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2025) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019 - 2022)
 * Nicolas Sourbier <nsourbie@insa-rennes.fr> (2020)
 * Pierre-Yves Le Rolland-Raumer <plerolla@insa-rennes.fr> (2020)
 * Quentin Vacher <qvacher@insa-rennes.fr> (2023 - 2025)
 *
 * GEGELATI is an open-source reinforcement learning framework for training
 * artificial intelligence based on Tangled Program Graphs (TPGs).
 *
 * This software is governed by the CeCILL-C license under French law and
 * abiding by the rules of distribution of free software. You can use,
 * modify and/ or redistribute the software under the terms of the CeCILL-C
 * license as circulated by CEA, CNRS and INRIA at the following URL
 * "http://www.cecill.info".
 *
 * As a counterpart to the access to the source code and rights to copy,
 * modify and redistribute granted by the license, users are provided only
 * with a limited warranty and the software's author, the holder of the
 * economic rights, and the successive licensors have only limited
 * liability.
 *
 * In this respect, the user's attention is drawn to the risks associated
 * with loading, using, modifying and/or developing or reproducing the
 * software by the user in light of its specific status of free software,
 * that may mean that it is complicated to manipulate, and that also
 * therefore means that it is reserved for developers and experienced
 * professionals having in-depth computer knowledge. Users are therefore
 * encouraged to load and test the software's suitability as regards their
 * requirements in conditions enabling the security of their systems and/or
 * data to be ensured and, more generally, to use and operate it in the
 * same conditions as regards security.
 *
 * The fact that you are presently reading this means that you have had
 * knowledge of the CeCILL-C license and that you accept its terms.
 */

#include <algorithm>
#include <fstream>
#include <gtest/gtest.h>
#include "util/individualUtils.h"
#include <numeric>
#include <sstream>
#include <string>

#include "instructions/set.h"
#include "instructions/lambdaInstruction.h"
#include "learn/stickGameWithOpponent.h"
#include "evaluation/predictionProblem.h"
#include "evaluation/reinforcementProblem.h"
#include "evaluation/evaluate.h"
#include "metrics/inputMetric.h"
#include "metrics/rewardsMetric.h"
#include "metrics/sampledInputMetric.h"

#include "evolution/basicEvolutionConfig.h"
#include "evaluation/dataset.h"
#include "evolution/originTPGEvolutionConfig.h"
#include "evolution/steps/exportStep.h"
#include "evolution/steps/lambdaStep.h"
#include "evolution/steps/logModule.h"

#include "activationFunctions/argMax.h"
#include "generators/individualValueGenerator.h"
#include "generators/listUniformGenerator.h"
#include "generators/multiGenerator.h"
#include "generators/numericUniformGenerator.h"

#include "representations/LGP.h"
#include "representations/TPG.h"

#include "mutation/pointMutator.h"
#include "reproduction/replicator.h"
#include "selection/randomSelector.h"
#include "selection/truncationSelector.h"
#include "fitnessAssignment/defaultAssigner.h"

#include "util/counterReset.h"

namespace {
    /// Register individuals by ID, to find the individuals selected by their ID.
    void addToIndex(std::unordered_map<uint64_t, std::shared_ptr<const Individual>>& index, const std::vector<std::shared_ptr<const Individual>>& individuals)
    {
        for(const std::shared_ptr<const Individual>& individual: individuals) {
            index.emplace(individual->getIndividualID(), individual);
        }
    }

    /// Return the individuals identified by their ID.
    std::vector<std::shared_ptr<const Individual>> resolve(const std::unordered_map<uint64_t, std::shared_ptr<const Individual>>& index, const std::vector<uint64_t>& ids)
    {
        std::vector<std::shared_ptr<const Individual>> individuals;
        for(uint64_t id: ids) {
            individuals.push_back(index.at(id));
        }
        return individuals;
    }
}

/**
 * Stick game played with one double, rounded down to an action and clamped between 0 and 2.
 *
 * Used to give a fitness to LGP individuals that bid in a TPG, so that output a double rather than an action.
 */
class StickGameWithDoubleAction : public Evaluation::ReinforcementEnvironment
{
  private:
    StickGameWithOpponent game;

  protected:
    void applyAction(const Data::DataValue& action) override
    {
        const double value = action.getData<double>()[0];
        size_t stickAction = 0;
        if (value >= 2) {
            stickAction = 2;
        } else if (value > 0) {
            stickAction = static_cast<size_t>(value);
        }
        this->game.doAction(Data::DataValue::scalar<size_t>(stickAction));
    }

  public:
    StickGameWithDoubleAction()
        : ReinforcementEnvironment(StickGameWithOpponent().getInputDimensions(), Dimensions::Requirement(Data::DataType::type<double>({1}))) {}

    bool isCopyable() const override { return true; }
    std::shared_ptr<Evaluation::ReinforcementEnvironment> cloneSharedPtr() const override { return std::make_shared<StickGameWithDoubleAction>(); }
    const std::vector<Data::DataValue>& getDataSources() const override { return this->game.getDataSources(); }
    void reset(size_t seed = 0) override { this->game.reset(seed); }
    bool isTerminal() const override { return this->game.isTerminal(); }
    double getLastReward() const override { return this->game.getLastReward(); }
};

class EvolutionAlgorithmTest : public ::testing::Test
{
  protected:
    Instructions::Set set;
    std::shared_ptr<Evaluation::ReinforcementEnvironment> le;


    virtual void SetUp()
    {
        CounterReset::counterReset();
        auto add = [](double a, double b) -> double { return a + b; };
        auto minus = [](int a, double b) -> double { return a - b; };
        auto times = [](double a, int b) -> double { return a * b; };
        auto div = [](int a, double b) -> double { return a / b; };
        
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, double>>(add));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, int, double>>(minus));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, double, int>>(times));
        set.add(std::make_shared<Instructions::LambdaInstruction<double, int, double>>(div));
    
        le = std::make_shared<StickGameWithOpponent>();
    }
};


TEST_F(EvolutionAlgorithmTest, customEvolutionLGP) {
    RNG::RNG rng;
    rng.setSeed(4);

    // Create representation
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    lgpRep->addOutputFunction(std::make_unique<ActivationFunctions::ArgMax<double>>(lgpRep->getDimensionFlow().getOutputDimension()));


    // Create Mutator and breeder
    Reproduction::Replicator breeder;
    Mutation::PointMutator mutator(0.5, 0.1, 0.1);

    // Create selectors
    Selection::RandomSelector parentSelection(true);
    Selection::TruncationSelector survivingSelection;
    FitnessAssignment::DefaultAssigner assigner(Metrics::RewardsMetric::staticHash());
    
    // Create evaluationAgent
    Evaluation::ReinforcementProblem problem(le, 3);
    const size_t nbThreads = 10;
    std::shared_ptr<Metrics::MetricMapTemplate> metrics 
        = std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::RewardsMetric>());


    size_t sizePopulation = 100;
    size_t nbOffspring = 100;

    // Initialize population
    std::unordered_map<uint64_t, std::shared_ptr<const Individual>> index;
    std::vector<std::shared_ptr<Individual>> individuals = Mutation::initIndividuals(mutator, lgpRep, *lgpRep->getGenotypeConstraint().makeGenerator(), sizePopulation, rng);
    std::vector<std::shared_ptr<const Individual>> population(individuals.begin(), individuals.end());
    addToIndex(index, population);

    // Initial evaluation
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> evaluationResults = 
            Evaluation::evaluateIndividuals(population, problem, metrics, 3, 0, Evaluation::Mode::TRAINING, nbThreads);
    // Fitness assignment 
    std::map<uint64_t, double> individualFitness = assigner.assignFitness(evaluationResults);

    size_t nbGen = 20;
    for (size_t idxGen = 0; idxGen < nbGen; idxGen++) {

        // Parent selection 
        std::vector<std::shared_ptr<const Individual>> parents = resolve(index, parentSelection.select(individualFitness, nbOffspring, rng));

        // Reproduce the parents
        std::vector<std::shared_ptr<Individual>> offspring = breeder.reproduce(parents, nbOffspring, rng);

        // Mutate the offspring
        Mutation::mutateIndividuals(mutator, offspring, *lgpRep->getGenotypeConstraint().makeGenerator(), rng);

        // Evaluate the population
        std::vector<std::shared_ptr<const Individual>> evaluatedIndividuals(population);
        evaluatedIndividuals.insert(evaluatedIndividuals.end(), offspring.begin(), offspring.end());
        addToIndex(index, std::vector<std::shared_ptr<const Individual>>(offspring.begin(), offspring.end()));
        evaluationResults = Evaluation::evaluateIndividuals(evaluatedIndividuals, problem, metrics, 3, idxGen, Evaluation::Mode::TRAINING, nbThreads);

        // Do replacement
        individualFitness = assigner.assignFitness(evaluationResults);
        population = resolve(index, survivingSelection.select(individualFitness, sizePopulation, rng));


        // Print best individual
        std::cout<<"At gen: "<<idxGen<<" - ID: "<<individualFitness.begin()->first 
        <<" and score: " << individualFitness.begin()->second <<std::endl;
    }
    ASSERT_EQ(1704165046166301501U, rng.uniformSample<uint64_t>(0, UINT64_MAX)) << "bouh bouh bouh th determinism";
}

TEST_F(EvolutionAlgorithmTest, customEvolutionLGP2) {

    // Create representation
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    lgpRep->addOutputFunction(std::make_unique<ActivationFunctions::ArgMax<double>>(lgpRep->getDimensionFlow().getOutputDimension()));
    
    // Create evaluationAgent
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    Evolution::BasicEvolutionConfig basic;
    basic.representation = lgpRep;
    basic.problem = problem;
    basic.sizePopulation = 100;
    basic.nbOffspring = 100;
    basic.nbTrainingIterations = 3;
    basic.nbThreads = 10;
    auto evolutionModule = basic.buildModule();
    Evolution::EvolutionData& data = evolutionModule->evolve(20, 4);

    ASSERT_EQ(1704165046166301501U, data.rng.uniformSample<uint64_t>(0, UINT64_MAX)) << "bouh bouh bouh th determinism";
}

TEST_F(EvolutionAlgorithmTest, predictionEvolution) {
    // Each sample has two different numbers, its class is the index of the highest one.
    const std::vector<Dimensions::Requirement> inputDimensions{Dimensions::Requirement(Data::DataType::type<double>({2}))};
    auto dataSet = std::make_shared<Evaluation::DataSet>(inputDimensions, Dimensions::Requirement(Data::DataType::type<size_t>()));
    for(size_t first = 0; first < 10; first++) {
        for(size_t second = 0; second < 10; second++) {
            if(first != second) {
                std::vector<Data::DataValue> inputs;
                inputs.push_back(Data::DataValue::array1d(std::vector<double>{double(first), double(second)}));
                dataSet->addData(std::move(inputs), Data::DataValue::scalar<size_t>(first > second ? 0 : 1));
            }
        }
    }

    auto lgpRep = std::make_shared<Representations::LGP>(inputDimensions, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({2}), 10, 20);
    lgpRep->addOutputFunction(std::make_unique<ActivationFunctions::ArgMax<double>>(lgpRep->getDimensionFlow().getOutputDimension()));

    Evolution::BasicEvolutionConfig basic;
    basic.representation = lgpRep;
    basic.problem = std::make_shared<Evaluation::PredictionProblem>(dataSet);
    basic.sizePopulation = 50;
    basic.nbOffspring = 50;
    basic.nbTrainingIterations = dataSet->size();
    auto evolutionModule = basic.buildModule();
    Evolution::EvolutionData& data = evolutionModule->evolve(10, 4);

    // Always predicting the same class is right half of the time.
    const std::map<uint64_t, double>& fitness = *data.get<std::map<uint64_t, double>>(basic.names.trainingFitness);
    const std::vector<std::shared_ptr<Individual>>& individuals = *data.get<std::vector<std::shared_ptr<Individual>>>(basic.names.population);
    const auto best = Util::bestIndividual({individuals.begin(), individuals.end()}, fitness);
    EXPECT_EQ(fitness.at(best->getIndividualID()), 1.0) << "Should learn to solve the problem";
}

TEST_F(EvolutionAlgorithmTest, customEvolutionTPGPlusLGP) {
    RNG::RNG rng;
    rng.setSeed(4);

    // Create representations
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 10);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);

    // Create Mutator and breeder
    Reproduction::Replicator breeder;
    Mutation::PointMutator mutator(0.5, 0.1, 0.1);

    // Create selectors
    Selection::RandomSelector parentSelection(true);
    Selection::TruncationSelector survivingSelection;
    FitnessAssignment::DefaultAssigner assigner(Metrics::RewardsMetric::staticHash());
    
    // Create evaluationAgent
    Evaluation::ReinforcementProblem problem(le, 3);
    // The LGP individuals output a double, not an action, so they play a version of the game with double actions.
    Evaluation::ReinforcementProblem problemLGP(std::make_shared<StickGameWithDoubleAction>(), 3);
    const size_t nbThreads = 20;
    std::shared_ptr<Metrics::MetricMapTemplate> metrics 
        = std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::RewardsMetric>());

    size_t sizePopulation = 100;
    size_t nbOffspring = 100;
    std::unordered_map<uint64_t, std::shared_ptr<const Individual>> index;

    // Initialize LGP population
    std::vector<std::shared_ptr<Individual>> individualsLGP = Mutation::initIndividuals(mutator, lgpRep, *lgpRep->getGenotypeConstraint().makeGenerator(), sizePopulation, rng);
    std::vector<std::shared_ptr<const Individual>> populationLGP(individualsLGP.begin(), individualsLGP.end());
    addToIndex(index, populationLGP);
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> evaluationResultsLGP = 
            Evaluation::evaluateIndividuals(populationLGP, problemLGP, metrics, 3, 0, Evaluation::Mode::TRAINING, nbThreads);
    // Fitness assignment 
    std::map<uint64_t, double> individualFitnessLGP = assigner.assignFitness(evaluationResultsLGP);

    // Initialize TPG population
    // Each node bids with a member picked in the LGP population, for an action.
    std::vector<std::shared_ptr<const Individual>> members = resolve(index, parentSelection.select(individualFitnessLGP, nbOffspring, rng));
    const std::pair<size_t, size_t> tpgRange = tpgRep->getGenotypeConstraint().getRangeAt(0);
    GraphBased::NodeGenerator initNodes;
    initNodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(members));
    initNodes.addGenerator(Generators::NumericUniformGenerator<size_t>(0, tpgRep->getNbActions() - 1));
    std::vector<std::shared_ptr<Individual>> individualsTPG = Mutation::initIndividuals(mutator, tpgRep, GraphBased::GenotypeGenerator(initNodes, tpgRange), sizePopulation, rng);
    std::vector<std::shared_ptr<const Individual>> populationTPG(individualsTPG.begin(), individualsTPG.end());
    addToIndex(index, populationTPG);
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> evaluationResultsTPG = 
            Evaluation::evaluateIndividuals(populationTPG, problem, metrics, 3, 0, Evaluation::Mode::TRAINING, nbThreads);
    // Fitness assignment 
    std::map<uint64_t, double> individualFitnessTPG = assigner.assignFitness(evaluationResultsTPG);

    size_t nbGen = 20;
    for (size_t idxGen = 0; idxGen < nbGen; idxGen++) {

        // LGP Evolution : variation
        std::vector<std::shared_ptr<const Individual>> parentsLGP = resolve(index, parentSelection.select(individualFitnessLGP, nbOffspring, rng));
        std::vector<std::shared_ptr<Individual>> offspringLGP = breeder.reproduce(parentsLGP, nbOffspring, rng);
        Mutation::mutateIndividuals(mutator, offspringLGP, *lgpRep->getGenotypeConstraint().makeGenerator(), rng);
        // LGP Evolution : evaluation
        std::vector<std::shared_ptr<const Individual>> evaluatedIndividualsLGP(populationLGP);
        evaluatedIndividualsLGP.insert(evaluatedIndividualsLGP.end(), offspringLGP.begin(), offspringLGP.end());
        addToIndex(index, std::vector<std::shared_ptr<const Individual>>(offspringLGP.begin(), offspringLGP.end()));
        evaluationResultsLGP = Evaluation::evaluateIndividuals(evaluatedIndividualsLGP, problemLGP, metrics, 3, idxGen, Evaluation::Mode::TRAINING, nbThreads);
        // LGP Evolution : replacement
        individualFitnessLGP = assigner.assignFitness(evaluationResultsLGP);
        populationLGP = resolve(index, survivingSelection.select(individualFitnessLGP, sizePopulation, rng));


        // TPG Evolution : variation
        std::vector<std::shared_ptr<const Individual>> parentsTPG = resolve(index, parentSelection.select(individualFitnessTPG, nbOffspring, rng));
        std::vector<std::shared_ptr<Individual>> offspringTPG = breeder.reproduce(parentsTPG, nbOffspring, rng);

        
        std::vector<std::shared_ptr<const Individual>> members = resolve(index, parentSelection.select(individualFitnessLGP, nbOffspring, rng));
        std::vector<std::shared_ptr<const Individual>> tangleds = resolve(index, parentSelection.select(individualFitnessTPG, nbOffspring, rng));
        // A mutated node bids with a member picked in the LGP population, for an action or, sometimes, a selected TPG.
        GraphBased::NodeGenerator nodes;
        nodes.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(members));
        Generators::MultiGenerator destination;
        destination.addGenerator(Generators::NumericUniformGenerator<size_t>(0, tpgRep->getNbActions() - 1), 0.999);
        destination.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(tangleds), 0.001);
        nodes.addGenerator(destination);
        Mutation::mutateIndividuals(mutator, offspringTPG, GraphBased::GenotypeGenerator(nodes, tpgRange), rng);
        // TPG Evolution : evaluation
        std::vector<std::shared_ptr<const Individual>> evaluatedIndividualsTPG(populationTPG);
        evaluatedIndividualsTPG.insert(evaluatedIndividualsTPG.end(), offspringTPG.begin(), offspringTPG.end());
        addToIndex(index, std::vector<std::shared_ptr<const Individual>>(offspringTPG.begin(), offspringTPG.end()));
        evaluationResultsTPG = Evaluation::evaluateIndividuals(evaluatedIndividualsTPG, problem, metrics, 3, idxGen, Evaluation::Mode::TRAINING, nbThreads);
        // TPG Evolution : replacement
        individualFitnessTPG = assigner.assignFitness(evaluationResultsTPG);
        populationTPG = resolve(index, survivingSelection.select(individualFitnessTPG, sizePopulation, rng));


        // Print best individual
        std::cout<<"ID: "<<individualFitnessTPG.begin()->first 
        <<" and score: " << individualFitnessTPG.begin()->second <<std::endl;
    }

    ASSERT_EQ(2919827829777650766U, rng.uniformSample<uint64_t>(0, UINT64_MAX)) << "bouh bouh bouh th determinism";
}


TEST_F(EvolutionAlgorithmTest, customEvolutionTPGPlusLGP2) {
    RNG::RNG rng;
    rng.setSeed(4);

    // Create representations
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);

    Mutation::PointMutator mutator(0.5, 0.1, 0.1);

    /** CUSTOM GENERATOR **/
    GraphBased::NodeGenerator bidNodes;
    bidNodes.addGenerator(Generators::IndividualValueGenerator(lgpRep, std::make_shared<Mutation::PointMutator>(0.5, 0.1, 0.1)));
    bidNodes.addGenerator(Generators::NumericUniformGenerator<size_t>(0, 3 - 1));
    GraphBased::GenotypeGenerator customGenerator(bidNodes, std::make_pair(2U, 10U), std::make_pair(2U, 2U));
    /** CUSTOM GENERATOR **/

    // Create Mutator and breeder
    Reproduction::Replicator breeder;

    // Create selectors
    Selection::RandomSelector parentSelection(true);
    Selection::TruncationSelector survivingSelection;
    FitnessAssignment::DefaultAssigner assigner(Metrics::RewardsMetric::staticHash());
    
    // Create evaluationAgent
    Evaluation::ReinforcementProblem problem(le, 3);
    const size_t nbThreads = 20;
    std::shared_ptr<Metrics::MetricMapTemplate> metrics 
        = std::make_shared<Metrics::MetricMapTemplate>(std::make_unique<Metrics::RewardsMetric>());


    size_t sizePopulation = 100;
    size_t nbOffspring = 100;
    std::unordered_map<uint64_t, std::shared_ptr<const Individual>> index;

    std::vector<std::shared_ptr<Individual>> individualsTPG = Mutation::initIndividuals(mutator, tpgRep, customGenerator, sizePopulation, rng);
    std::vector<std::shared_ptr<const Individual>> populationTPG(individualsTPG.begin(), individualsTPG.end());
    addToIndex(index, populationTPG);
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>> evaluationResultsTPG = 
            Evaluation::evaluateIndividuals(populationTPG, problem, metrics, 3, UINT64_MAX, Evaluation::Mode::TRAINING, nbThreads);
    // Fitness assignment 
    std::map<uint64_t, double> individualFitnessTPG = assigner.assignFitness(evaluationResultsTPG);

    size_t nbGen = 20;
    for (size_t idxGen = 0; idxGen < nbGen; idxGen++) {

        // TPG Evolution : variation
        std::vector<std::shared_ptr<const Individual>> parentsTPG = resolve(index, parentSelection.select(individualFitnessTPG, nbOffspring, rng));
        std::vector<std::shared_ptr<Individual>> offspringTPG = breeder.reproduce(parentsTPG, nbOffspring, rng);

        Mutation::mutateIndividuals(mutator, offspringTPG, customGenerator, rng);
        // TPG Evolution : evaluation
        std::vector<std::shared_ptr<const Individual>> evaluatedIndividualsTPG(populationTPG);
        evaluatedIndividualsTPG.insert(evaluatedIndividualsTPG.end(), offspringTPG.begin(), offspringTPG.end());
        addToIndex(index, std::vector<std::shared_ptr<const Individual>>(offspringTPG.begin(), offspringTPG.end()));
        evaluationResultsTPG = Evaluation::evaluateIndividuals(evaluatedIndividualsTPG, problem, metrics, 3, idxGen, Evaluation::Mode::TRAINING, nbThreads);
        // TPG Evolution : replacement
        individualFitnessTPG = assigner.assignFitness(evaluationResultsTPG);
        populationTPG = resolve(index, survivingSelection.select(individualFitnessTPG, sizePopulation, rng));

        // Print best individual
        std::cout<<"ID: "<<individualFitnessTPG.begin()->first << " and score: " << individualFitnessTPG.begin()->second<<std::endl;
    }
    ASSERT_EQ(Individual::getIndividualIDCounter(), 3639) << "boug boug ";
    
    ASSERT_EQ(8946111367163773343U, rng.uniformSample<uint64_t>(0, UINT64_MAX)) << "bouh bouh bouh th determinism";
}


namespace {
    // Settings of the TPG evolution of the tests, with the seed 4.
    Evolution::OriginTPGEvolutionConfig makeTPG(std::shared_ptr<const Representations::TPG> tpgRep, std::shared_ptr<const Representations::LGP> lgpRep,
                                          std::shared_ptr<Evaluation::Problem> problem, size_t sizePopulation, size_t nbOffspring, size_t nbTrainingIterations)
    {
        Evolution::OriginTPGEvolutionConfig tpg;
        tpg.representation = tpgRep;
        tpg.memberRepresentation = lgpRep;
        tpg.problem = problem;
        tpg.sizePopulation = sizePopulation;
        tpg.nbOffspring = nbOffspring;
        tpg.nbTrainingIterations = nbTrainingIterations;
        return tpg;
    }
}

TEST_F(EvolutionAlgorithmTest, originTPGPipeline) {
    // Create representations
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);

    // Create evaluationAgent
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 100, 100, 3);
    auto evolutionModule = tpg.buildModule();
    const Evolution::BasicEvolutionConfig::Names population;
    Evolution::EvolutionData& data = evolutionModule->evolve(20, 4);

    // Steps of the preset
    const std::string summary = evolutionModule->summary();
    for(const std::string& stepName: {"CreateArchive", "ParentSelection", "Mutation", "SurvivorSelection", "ProtectAggregated", "UpdateArchive"}) {
        EXPECT_NE(summary.find(stepName), std::string::npos) << stepName;
    }

    // The archive is a data of the population, filled with inputs of the population.
    ASSERT_TRUE(data.has(Evolution::OriginTPGEvolutionConfig::TPGNames().archive));
    const std::shared_ptr<const Evaluation::DataSet> archive = data.get<Evaluation::DataSet>(Evolution::OriginTPGEvolutionConfig::TPGNames().archive);
    EXPECT_GT(archive->size(), 0U);
    EXPECT_LE(archive->size(), 50U);

    // Every vertex of the graphs is valid, with a number of nodes following the representation.
    const std::vector<std::shared_ptr<Individual>>& individuals = *data.get<std::vector<std::shared_ptr<Individual>>>(population.population);
    const std::vector<std::shared_ptr<const Individual>> vertices = Evolution::getAllVertices({individuals.begin(), individuals.end()});
    ASSERT_FALSE(vertices.empty());
    for(const std::shared_ptr<const Individual>& vertex: vertices) {
        EXPECT_TRUE(vertex->isValid());
        EXPECT_LE(vertex->getGenotype().getNodeGroup(0).getSize(), 10U);
    }
    EXPECT_FALSE(Evolution::getMembersOf(vertices, *lgpRep).empty());
    EXPECT_NE(Util::bestIndividual({individuals.begin(), individuals.end()}, *data.get<std::map<uint64_t, double>>(population.trainingFitness)), nullptr);
}

TEST_F(EvolutionAlgorithmTest, originTPGPipelineIsDeterministicWithThreads) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    uint64_t lastRng[2];
    size_t nbIndividuals[2];
    size_t nbVertices[2];
    const size_t nbThreads[2] = {1, 10};
    for(size_t idx = 0; idx < 2; idx++) {
        CounterReset::counterReset();
        Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 100, 100, 3);
        tpg.nbThreads = nbThreads[idx];
        auto evolutionModule = tpg.buildModule();
        Evolution::EvolutionData& data = evolutionModule->evolve(20, 4);
        lastRng[idx] = data.rng.uniformSample<uint64_t>(0, UINT64_MAX);
        nbIndividuals[idx] = Individual::getIndividualIDCounter();
        const std::vector<std::shared_ptr<Individual>>& individuals = *data.get<std::vector<std::shared_ptr<Individual>>>(Evolution::BasicEvolutionConfig::Names().population);
        nbVertices[idx] = Evolution::getAllVertices({individuals.begin(), individuals.end()}).size();
    }

    EXPECT_EQ(lastRng[0], lastRng[1]) << "Evolution should not depend on the number of threads";
    EXPECT_EQ(nbIndividuals[0], nbIndividuals[1]) << "Evolution should not depend on the number of threads";
    EXPECT_EQ(nbVertices[0], nbVertices[1]) << "Evolution should not depend on the number of threads";
}

TEST_F(EvolutionAlgorithmTest, originTPGPipelineProtectsAggregatedVertices) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 50, 100, 3);
    tpg.archiveSize = 0;
    auto evolutionModule = tpg.buildModule();
    EXPECT_TRUE(evolutionModule->getInitialization()->has("ProtectAggregated"));
    EXPECT_TRUE(evolutionModule->has("ProtectAggregated"));

    // After each generation, no root is referenced by another root.
    size_t nbChecks = 0;
    const auto individuals = Evolution::BasicEvolutionConfig::Names().population;
    evolutionModule->addSubModule(std::make_shared<Evolution::LambdaStep>("CheckRoots", [&nbChecks, individuals](Evolution::EvolutionData& data) {
        std::set<uint64_t> roots;
        for(const auto& root: *data.get<std::vector<std::shared_ptr<Individual>>>(individuals)) {
            roots.insert(root->getIndividualID());
        }
        for(const auto& root: *data.get<std::vector<std::shared_ptr<Individual>>>(individuals)) {
            for(const auto& subVertex: Evolution::getSubVertices(*root)) {
                EXPECT_EQ(roots.count(subVertex->getIndividualID()), 0U) << "A referenced vertex should not be a root";
            }
        }
        nbChecks++;
    }, std::set<std::string>{individuals}));
    Evolution::EvolutionData& data = evolutionModule->evolve(30, 4);
    const size_t nbProtected = data.get<std::map<uint64_t, std::shared_ptr<Individual>>>(Evolution::OriginTPGEvolutionConfig::TPGNames().protectedVertices)->size();

    EXPECT_EQ(nbChecks, 30U);
    // Every protected vertex is still reachable, through the graphs of the population.
    const std::vector<std::shared_ptr<Individual>>& roots = *data.get<std::vector<std::shared_ptr<Individual>>>(individuals);
    EXPECT_GE(Evolution::getAllVertices({roots.begin(), roots.end()}).size(), roots.size() + nbProtected);
}

TEST_F(EvolutionAlgorithmTest, originTPGPipelineWithoutProtection) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 50, 100, 3);
    tpg.archiveSize = 0;
    tpg.protectAggregated = false;
    auto evolutionModule = tpg.buildModule();
    EXPECT_FALSE(evolutionModule->has("ProtectAggregated"));
    EXPECT_FALSE(evolutionModule->has("UpdateArchive"));
    EXPECT_FALSE(evolutionModule->getInitialization()->has("CreateArchive"));
    Evolution::EvolutionData& data = evolutionModule->evolve(5, 4);
    EXPECT_EQ(data.get<std::vector<std::shared_ptr<Individual>>>(Evolution::BasicEvolutionConfig::Names().population)->size(), 50U);
}

TEST_F(EvolutionAlgorithmTest, originTPGSettingsAreChecked) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    // Order of the steps of the preset.
    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 20, 20, 2);
    auto evolutionModule = tpg.buildModule();
    auto stepNames = [](const Evolution::Module& container) {
        std::vector<std::string> names;
        for(const auto& step: container.getSteps()) {
            names.push_back(step->name());
        }
        return names;
    };
    EXPECT_EQ(stepNames(*evolutionModule->getInitialization()),
        (std::vector<std::string>{"CreateArchive", "UpdateGenerator", "InitPopulation", "InitialEvaluation", "TrainingFitness", "ProtectAggregated", "UpdateArchive"}));
    EXPECT_EQ(stepNames(*evolutionModule),
        (std::vector<std::string>{"ParentSelection", "Reproduction", "UpdateGenerator", "UpdatePotentialNodes", "Mutation", "ConcatCandidates", "TrainingEvaluation", "TrainingFitness", "SurvivorSelection",
                                  "ProtectAggregated", "UpdateArchive", "Log"}));
    evolutionModule->evolve(3, 4);

    // The representation must be a TPG, and the members are required.
    auto policyRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    policyRep->addOutputFunction(std::make_unique<ActivationFunctions::ArgMax<double>>(policyRep->getDimensionFlow().getOutputDimension()));
    Evolution::OriginTPGEvolutionConfig notTPG = tpg;
    notTPG.representation = policyRep;
    EXPECT_THROW(notTPG.buildModule(), std::runtime_error) << "The population is not made of TPG";
    Evolution::OriginTPGEvolutionConfig noMembers = tpg;
    noMembers.memberRepresentation = nullptr;
    EXPECT_THROW(noMembers.buildModule(), std::runtime_error) << "The members are required";

    // The members must read the inputs of the TPG and output a double.
    const std::vector<Dimensions::Requirement> otherInputs{Dimensions::Requirement(Data::DataType::type<double>({4}))};
    Evolution::OriginTPGEvolutionConfig wrongInputs = tpg;
    wrongInputs.memberRepresentation = std::make_shared<Representations::LGP>(otherInputs, Data::DataType::type<double>({8}), set, Data::DataType::type<double>({1}), 10, 20);
    EXPECT_THROW(wrongInputs.buildModule(), std::runtime_error) << "The members have other inputs";
    Evolution::OriginTPGEvolutionConfig wrongOutput = tpg;
    wrongOutput.memberRepresentation = policyRep;
    EXPECT_THROW(wrongOutput.buildModule(), std::runtime_error) << "The members output an action";
}

TEST_F(EvolutionAlgorithmTest, originTPGGeneratorAndMutation) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    // The mutation of the vertices can be changed.
    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    tpg.logOutput = nullptr;
    tpg.mutation = std::make_shared<Mutation::PointMutator>(0.2, 0.5, 0.5);
    auto evolutionModule = tpg.buildModule();
    Evolution::EvolutionData& data = evolutionModule->evolve(3, 4);
    EXPECT_EQ(data.get<Mutation::Mutator>("PointMutator"), tpg.mutation);

    // The generator is ignored with a warning, which is not written when the same settings are built twice.
    testing::internal::CaptureStderr();
    tpg.buildModule();
    EXPECT_EQ(testing::internal::GetCapturedStderr(), "");
    tpg.generator = lgpRep->getGenotypeConstraint().makeGenerator();
    testing::internal::CaptureStderr();
    tpg.buildModule();
    EXPECT_NE(testing::internal::GetCapturedStderr().find("the generator is ignored"), std::string::npos);
}

TEST_F(EvolutionAlgorithmTest, originTPGMemberGenerator) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);
    const std::string generatorName = Evolution::OriginTPGEvolutionConfig::TPGNames().memberGenerator;

    // Without generator of the members, nothing is added to the data.
    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    tpg.logOutput = nullptr;
    EXPECT_FALSE(tpg.buildModule()->getData().has(generatorName));

    // The members always have 12 nodes with this generator, at the initialization and after the mutations.
    const std::unique_ptr<GraphBased::GenotypeGenerator> naive = lgpRep->getGenotypeConstraint().makeGenerator();
    tpg.memberGenerator = std::make_shared<GraphBased::GenotypeGenerator>(naive->getNodeGeneratorAt(0), std::make_pair<size_t, size_t>(12, 12));
    auto evolutionModule = tpg.buildModule();
    Evolution::EvolutionData& data = evolutionModule->evolve(5, 4);
    EXPECT_EQ(data.get<GraphBased::GenotypeGenerator>(generatorName), tpg.memberGenerator);
    const std::vector<std::shared_ptr<Individual>>& roots = *data.get<std::vector<std::shared_ptr<Individual>>>(tpg.names.population);
    const std::vector<std::shared_ptr<const Individual>> members = Evolution::getMembersOf(
        Evolution::getAllVertices(std::vector<std::shared_ptr<const Individual>>(roots.begin(), roots.end())), *lgpRep);
    ASSERT_FALSE(members.empty());
    for(const std::shared_ptr<const Individual>& member: members) {
        ASSERT_EQ(member->getGenotype().getNodeGroup(0).getSize(), 12U);
    }
}

TEST_F(EvolutionAlgorithmTest, originTPGFixedArchive) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);

    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    tpg.isArchiveFixed = true;
    auto evolutionModule = tpg.buildModule();
    Evolution::EvolutionData& data = evolutionModule->evolve(0, 4);

    // The inputs of the archive are sampled during the initialization, then they do not change.
    const std::shared_ptr<const Evaluation::DataSet> archive = data.get<Evaluation::DataSet>(Evolution::OriginTPGEvolutionConfig::TPGNames().archive);
    const size_t size = archive->size();
    ASSERT_GT(size, 0U);
    const Data::DataValue firstInput = archive->getInputsAt(0).at(0).clone();
    evolutionModule->runGenerations(3);
    EXPECT_EQ(archive->size(), size);
    EXPECT_EQ(archive->getInputsAt(0).at(0), firstInput);
}

TEST_F(EvolutionAlgorithmTest, originTPGFixedArchiveInputsMeasuredOnce) {
    auto lgpRep = std::make_shared<Representations::LGP>(le->getInputDimensions(), Data::DataType::type<double>({8}), set, Data::DataType::type<double>({3}), 10, 20);
    auto tpgRep = std::make_shared<Representations::TPG>(le->getInputDimensions(), 3, 2, 10);
    auto problem = std::make_shared<Evaluation::ReinforcementProblem>(le, 3);
    using MetricMaps = std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>;
    const std::string metricsName = Evolution::BasicEvolutionConfig::Names().trainingMetrics;

    // A fixed archive: the inputs are measured by the initial evaluation only, the training metrics do not keep them.
    Evolution::OriginTPGEvolutionConfig tpg = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    tpg.isArchiveFixed = true;
    auto evolutionModule = tpg.buildModule();
    const uint64_t inputHash = Metrics::SampledInputMetric(tpg.archiveInputProbability, tpg.archiveMaxInputs).hash();
    EXPECT_FALSE(tpg.trainingMetricTemplate->hasMetricHash(inputHash));
    Evolution::EvolutionData& data = evolutionModule->evolve(0, 4);
    EXPECT_FALSE(data.get<MetricMaps>(metricsName)->begin()->second->getMetricValues<Metrics::InputMetric>(inputHash).empty());
    evolutionModule->runGenerations(1);
    for(const auto& [id, metrics]: *data.get<MetricMaps>(metricsName)) {
        EXPECT_TRUE(metrics->getMetricValues<Metrics::InputMetric>(inputHash).empty());
    }

    // The settings of the sampled inputs: at most 3 inputs per evaluation, and the archive is still filled.
    Evolution::OriginTPGEvolutionConfig sampled = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    sampled.isArchiveFixed = true;
    sampled.archiveInputProbability = 0.5;
    sampled.archiveMaxInputs = 3;
    auto sampledModule = sampled.buildModule();
    Evolution::EvolutionData& sampledData = sampledModule->evolve(0, 4);
    for(const auto& [id, metrics]: *sampledData.get<MetricMaps>(metricsName)) {
        for(const auto& [hash, inputMetric]: metrics->getMetricValues<Metrics::InputMetric>(Metrics::SampledInputMetric(0.5, 3).hash())) {
            EXPECT_LE(inputMetric->getInputs().size(), 3U);
        }
    }
    EXPECT_GT(sampledData.get<Evaluation::DataSet>(Evolution::OriginTPGEvolutionConfig::TPGNames().archive)->size(), 0U);

    // An invalid probability is refused when the module is built.
    Evolution::OriginTPGEvolutionConfig invalid = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    invalid.archiveInputProbability = 0.0;
    EXPECT_THROW(invalid.buildModule(), std::invalid_argument);

    // An archive that is not fixed measures the inputs at each generation.
    Evolution::OriginTPGEvolutionConfig notFixed = makeTPG(tpgRep, lgpRep, problem, 10, 10, 2);
    auto notFixedModule = notFixed.buildModule();
    EXPECT_TRUE(notFixed.trainingMetricTemplate->hasMetricHash(inputHash));
    Evolution::EvolutionData& notFixedData = notFixedModule->evolve(1, 4);
    for(const auto& [id, metrics]: *notFixedData.get<MetricMaps>(metricsName)) {
        EXPECT_FALSE(metrics->getMetricValues<Metrics::InputMetric>(inputHash).empty());
    }
}
