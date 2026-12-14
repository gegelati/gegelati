#include "evolution/originTPGEvolutionConfig.h"
#include "util/individualUtils.h"

#include <iostream>
#include <stdexcept>
#include <map>
#include <queue>

#include "generators/individualValueGenerator.h"
#include "generators/numericUniformGenerator.h"
#include "evolution/steps/assignFitnessStep.h"
#include "evolution/steps/evaluateStep.h"
#include "evolution/steps/initPopulationStep.h"
#include "evolution/steps/reproduceStep.h"
#include "evolution/steps/selectStep.h"
#include "evolution/steps/tpgSteps.h"
#include "metrics/sampledInputMetric.h"
#include "mutation/pointMutator.h"

void Evolution::OriginTPGEvolutionConfig::updateEmptyComponents()
{
    if(this->mutation == nullptr) {
        this->mutation = std::make_shared<Mutation::NodeTransferMutation>(0.1, 0.7, 0.7);
    }
    if(this->memberMutation == nullptr) {
        this->memberMutation = std::make_shared<Mutation::PointMutator>(0.2, 0.5, 0.5, 0.5, "MemberMutator");
    }

    const std::shared_ptr<const Representations::TPG> tpg = std::dynamic_pointer_cast<const Representations::TPG>(this->representation);
    if(tpg == nullptr) {
        throw std::runtime_error("Evolution::OriginTPGEvolutionConfig: the representation must be a TPG");
    }
    if(this->memberRepresentation == nullptr) {
        throw std::runtime_error("Evolution::OriginTPGEvolutionConfig: the representation of the members must be set");
    }

    if(this->generator != nullptr && this->generator != this->defaultGenerator) {
        std::cerr << "Warning: Evolution::OriginTPGEvolutionConfig: the generator is ignored, replace the UpdateGenerator steps of the module after the build to change it." << std::endl;
    }

    // The generator of the teams, set before the basic components so that no generator is made from the constraint of the TPG: each node
    // has a new member, created with the member mutator, and an action (as UpdateGeneratorStep, which replaces it before the population is created).
    GraphBased::NodeGenerator bidNodes;
    bidNodes.addGenerator(Generators::IndividualValueGenerator(this->memberRepresentation, this->memberMutation));
    bidNodes.addGenerator(Generators::NumericUniformGenerator<size_t>(0, tpg->getNbActions() - 1));
    const std::pair<size_t, size_t> range = tpg->getGenotypeConstraint().getRangeAt(0);
    this->defaultGenerator = std::make_shared<GraphBased::GenotypeGenerator>(bidNodes, range, std::make_pair(range.first, range.first));
    this->generator = this->defaultGenerator;

    BasicEvolutionConfig::updateEmptyComponents();
    if(!Dimensions::DimensionFlow::acceptsRequirements(this->representation->getDimensionFlow().getInputDimensions(),
                                                       this->memberRepresentation->getDimensionFlow().getInputDimensions())) {
        throw std::runtime_error("Evolution::OriginTPGEvolutionConfig: input requirements not compatible between the TPG and the members");
    }
    if(!this->memberRepresentation->getDimensionFlow().getOutputDimension().isCompatibleWith(Dimensions::Requirement(Data::DataType::type<double>()))) {
        throw std::runtime_error("Evolution::OriginTPGEvolutionConfig: the members must output a double");
    }

    // The archive samples the inputs measured by the training evaluations (ignored if already in the template). A fixed archive
    // only samples them at the initialization, whose evaluation has its own template (see buildModule).
    if(this->archiveSize > 0 && !this->isArchiveFixed) {
        this->trainingMetricTemplate->addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(this->archiveInputProbability, this->archiveMaxInputs));
    }
}

void Evolution::OriginTPGEvolutionConfig::addComponents(Module& module) const
{
    BasicEvolutionConfig::addComponents(module);

    // Components of the members, read by the generator of the vertices. Their names must not be used by the components already stored.
    EvolutionData& data = module.getData();
    std::set<std::string> components = data.dataNames();
    this->checkNamesUnique(components, {this->memberRepresentation->getName(), this->memberMutation->getName()});
    data.set(this->memberRepresentation->getName(), this->memberRepresentation);
    data.set(this->memberMutation->getName(), this->memberMutation);
}

std::shared_ptr<Evolution::Module> Evolution::OriginTPGEvolutionConfig::buildModule()
{
    // Step 1: build the basic evolution (it updates the empty components), its steps are then changed for the TPG.
    std::shared_ptr<Module> evolutionModule = BasicEvolutionConfig::buildModule();
    Module& initModule = *evolutionModule->getInitialization();
    const bool withArchive = this->archiveSize > 0;
    const std::string archiveName = withArchive ? this->tpgNames.archive : "";
    // The archive finds its inputs in the training metrics by the hash of the metric sampling them, which depends on its settings.
    const uint64_t archiveInputMetric = withArchive ? Metrics::SampledInputMetric(this->archiveInputProbability, this->archiveMaxInputs).hash() : 0;

    // Step 2: change the initialization.

    // The archive is created first, then the generator of the vertices, pointing to actions only, before the vertices.
    if(withArchive) {
        initModule.insertBefore(this->names.initPopulationStep, std::make_shared<CreateArchiveStep>(
            this->tpgNames.archive, this->representation->getDimensionFlow().getInputDimensions(), this->tpgNames.createArchiveStep));
    }
    initModule.insertBefore(this->names.initPopulationStep, std::make_shared<UpdateGeneratorStep>(
        this->names.generator, this->representation->getName(), this->memberRepresentation->getName(),
        this->memberMutation->getName(), archiveName, "", this->teamDestinationProbability, this->tpgNames.updateGeneratorStep));

    // A fixed archive measures the inputs during the initial evaluation only: the training metrics and the inputs.
    if(withArchive && this->isArchiveFixed) {
        std::shared_ptr<Metrics::MetricMapTemplate> archiveMetricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
        for(const auto& [hash, metric]: this->trainingMetricTemplate->emptyMetrics) {
            archiveMetricTemplate->addRequiredMetric(metric->cloneEmptyPtr());
        }
        archiveMetricTemplate->addRequiredMetric(std::make_unique<Metrics::SampledInputMetric>(this->archiveInputProbability, this->archiveMaxInputs));

        EvolutionData& data = evolutionModule->getData();
        std::set<std::string> components = data.dataNames();
        this->checkNamesUnique(components, {this->tpgNames.archiveMetricTemplate});
        data.set(this->tpgNames.archiveMetricTemplate, std::move(archiveMetricTemplate));

        initModule.replace(this->names.initialEvaluationStep, std::make_shared<EvaluateStep>(
            std::vector<std::string>{this->names.population},
            this->names.trainingMetrics, this->problem->getName(), this->tpgNames.archiveMetricTemplate,
            this->nbTrainingIterations, Evaluation::Mode::TRAINING, this->nbThreads, this->names.initialEvaluationStep));
    }

    // After the fitness: protection of the aggregated vertices, then update of the archive.
    std::string position = this->names.trainingFitnessStep;
    if(this->protectAggregated) {
        initModule.insertAfter(position, std::make_shared<ProtectAggregatedStep>(
            this->names.population, this->tpgNames.protectedVertices, this->tpgNames.aggregators, this->tpgNames.protectAggregatedStep));
        position = this->tpgNames.protectAggregatedStep;
    }
    if(withArchive) {
        initModule.insertAfter(position, std::make_shared<UpdateArchiveStep>(
            this->names.population, this->names.trainingMetrics, archiveInputMetric, this->tpgNames.archive, this->memberRepresentation->getName(),
            this->archiveSize, this->isArchiveFixed, this->tpgNames.updateArchiveStep));
    }

    // Step 3: change the generation.

    // Mutation of the offspring, with a generator whose destinations can be the current vertices.
    evolutionModule->insertBefore(this->names.mutationStep, std::make_shared<UpdateGeneratorStep>(
        this->names.generator, this->representation->getName(), this->memberRepresentation->getName(),
        this->memberMutation->getName(), archiveName, this->names.population, this->teamDestinationProbability, this->tpgNames.updateGeneratorStep));
    // A node transfer needs the population, from which the nodes are transferred.
    if(std::dynamic_pointer_cast<Mutation::NodeTransferMutation>(this->mutation) != nullptr) {
        evolutionModule->replace(this->names.mutationStep, std::make_shared<MutateVerticesStep>(
            this->names.offspring, this->names.population, this->names.generator,
            this->mutation->getName(), this->nbThreads, this->names.mutationStep));
    }

    // After the surviving selection: protection of the aggregated vertices, then update of the archive.
    position = this->names.survivorSelectionStep;
    if(this->protectAggregated) {
        evolutionModule->insertAfter(position, std::make_shared<ProtectAggregatedStep>(
            this->names.population, this->tpgNames.protectedVertices, this->tpgNames.aggregators, this->tpgNames.protectAggregatedStep));
        position = this->tpgNames.protectAggregatedStep;
    }
    if(withArchive) {
        evolutionModule->insertAfter(position, std::make_shared<UpdateArchiveStep>(
            this->names.population, this->names.trainingMetrics, archiveInputMetric, this->tpgNames.archive, this->memberRepresentation->getName(),
            this->archiveSize, this->isArchiveFixed, this->tpgNames.updateArchiveStep));
    }
    return evolutionModule;
}

double Evolution::OriginTPGEvolutionConfig::getNbVertices(const EvolutionData& data, const std::string& roots)
{
    const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(roots);
    return static_cast<double>(getAllVertices(std::vector<std::shared_ptr<const Individual>>(list.begin(), list.end())).size());
}

double Evolution::OriginTPGEvolutionConfig::getNbMembers(const EvolutionData& data, const std::string& roots, const std::string& memberRepresentation)
{
    const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(roots);
    const Representations::Representation& members = *data.get<const Representations::Representation>(memberRepresentation);
    return static_cast<double>(getMembersOf(getAllVertices(std::vector<std::shared_ptr<const Individual>>(list.begin(), list.end())), members).size());
}

std::shared_ptr<Evolution::LogModule> Evolution::OriginTPGEvolutionConfig::buildLogModule() const
{
    std::shared_ptr<LogModule> log = BasicEvolutionConfig::buildLogModule();

    // The number of vertices and of members of the graphs of the population, after its size.
    const std::string roots = this->names.population;
    const std::string memberRepresentation = this->memberRepresentation->getName();
    log->insertAfter("Pop_Size", std::make_shared<LogColumnStep>("NbVertex",
        [roots](const EvolutionData& data) { return getNbVertices(data, roots); }, 0, std::set<std::string>{roots}));
    log->insertAfter("NbVertex", std::make_shared<LogColumnStep>("NbMember",
        [roots, memberRepresentation](const EvolutionData& data) { return getNbMembers(data, roots, memberRepresentation); }, 0, std::set<std::string>{roots, memberRepresentation}));
    return log;
}

std::vector<std::shared_ptr<const Individual>> Evolution::getSubVertices(const Individual& vertex)
{
    // The sub-vertices are the referenced individuals of the representation of the vertex.
    return Util::getMemberIndividuals(vertex, vertex.getRepresentation());
}

std::vector<std::shared_ptr<const Individual>> Evolution::getAllVertices(const std::vector<std::shared_ptr<const Individual>>& roots)
{
    std::map<uint64_t, std::shared_ptr<const Individual>> vertices;
    std::queue<std::shared_ptr<const Individual>> toControl;
    for(const std::shared_ptr<const Individual>& root: roots) {
        if(vertices.emplace(root->getIndividualID(), root).second) {
            toControl.push(root);
        }
    }

    while(!toControl.empty()) {
        const std::shared_ptr<const Individual> current = toControl.front();
        toControl.pop();
        const std::vector<std::shared_ptr<const Individual>> subVertices = getSubVertices(*current);
        for(const std::shared_ptr<const Individual>& subVertex: subVertices) {
            if(vertices.emplace(subVertex->getIndividualID(), subVertex).second) {
                toControl.push(subVertex);
            }
        }
    }

    std::vector<std::shared_ptr<const Individual>> result;
    for(const auto& [id, vertex]: vertices) {
        result.push_back(vertex);
    }
    return result;
}

std::vector<std::shared_ptr<const Individual>> Evolution::getMembersOf(const std::vector<std::shared_ptr<const Individual>>& vertices, const Representations::Representation& memberRepresentation)
{
    std::map<uint64_t, std::shared_ptr<const Individual>> members;
    for(const std::shared_ptr<const Individual>& vertex: vertices) {
        const std::vector<std::shared_ptr<const Individual>> vertexMembers = Util::getMemberIndividuals(*vertex, memberRepresentation);
        for(const std::shared_ptr<const Individual>& member: vertexMembers) {
            members.emplace(member->getIndividualID(), member);
        }
    }

    std::vector<std::shared_ptr<const Individual>> result;
    for(const std::pair<const uint64_t, std::shared_ptr<const Individual>>& member: members) {
        result.push_back(member.second);
    }
    return result;
}
