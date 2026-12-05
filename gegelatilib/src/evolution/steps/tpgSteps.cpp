#include "evolution/steps/tpgSteps.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>

#include "util/individualUtils.h"
#include <unordered_map>

#include "generators/listUniformGenerator.h"
#include "generators/multiGenerator.h"
#include "generators/numericUniformGenerator.h"
#include "generators/individualValueArchiveGenerator.h"
#include "generators/individualValueGenerator.h"
#include "graphBased/genotypeGenerator.h"
#include "graphBased/nodeGenerator.h"
#include "metrics/inputMetric.h"
#include "representations/TPG.h"
#include "evolution/originTPGEvolutionConfig.h"

Evolution::MutateVerticesStep::MutateVerticesStep(std::string individuals, std::string roots, std::string generator,
                                                  std::string mutator, size_t nbThreads, std::string name)
    : Module(std::move(name)), individuals{std::move(individuals)}, roots{std::move(roots)}, generator{std::move(generator)}, mutator{std::move(mutator)},
      nbThreads{nbThreads}
{
    this->require(this->individuals);
    this->require(this->roots);
    this->require(this->generator);
    this->require(this->mutator);
}

std::string Evolution::MutateVerticesStep::details() const
{
    return std::to_string(this->nbThreads) + " thread(s)";
}

void Evolution::MutateVerticesStep::apply(EvolutionData& data)
{
    // The roots are only shared with the mutation while mutating, so the step does not keep them alive.
    Mutation::NodeTransferMutation* transfer = dynamic_cast<Mutation::NodeTransferMutation*>(data.get<Mutation::Mutator>(this->mutator).get());
    if(transfer == nullptr) {
        throw std::runtime_error("Evolution::MutateVerticesStep: the mutator " + this->mutator + " must be a NodeTransferMutation");
    }
    const std::vector<std::shared_ptr<Individual>>& roots = *data.get<std::vector<std::shared_ptr<Individual>>>(this->roots);
    transfer->setPotentialNodes(std::make_shared<const std::vector<std::shared_ptr<const Individual>>>(roots.begin(), roots.end()));
    Mutation::mutateIndividualsInParallel(*transfer, *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals), *data.get<GraphBased::GenotypeGenerator>(this->generator), data.rng, this->nbThreads);
    transfer->setPotentialNodes(nullptr);
}

Evolution::UpdateGeneratorStep::UpdateGeneratorStep(std::string generator, std::string representation, std::string memberRepresentation,
                                                    std::string memberMutator, std::string archive, std::string vertices, double teamDestinationProbability, std::string name)
    : Module(std::move(name)), generator{std::move(generator)}, representation{std::move(representation)},
      memberRepresentation{std::move(memberRepresentation)}, memberMutator{std::move(memberMutator)}, archive{std::move(archive)}, vertices{std::move(vertices)},
      teamDestinationProbability{teamDestinationProbability}
{
    this->require(this->representation);
    this->require(this->memberRepresentation);
    this->require(this->memberMutator);
    if(!this->archive.empty()) {
        this->require(this->archive);
    }
    if(!this->vertices.empty()) {
        this->require(this->vertices);
    }
    this->provide(this->generator);
}


void Evolution::UpdateGeneratorStep::apply(EvolutionData& data)
{
    const Representations::TPG* tpg = dynamic_cast<const Representations::TPG*>(data.get<const Representations::Representation>(this->representation).get());
    if(tpg == nullptr) {
        throw std::runtime_error("Evolution::UpdateGeneratorStep: the representation " + this->representation + " must be a TPG");
    }
    const std::shared_ptr<const Representations::Representation> members = data.get<const Representations::Representation>(this->memberRepresentation);
    const std::shared_ptr<const Mutation::Mutator> mutator = data.get<Mutation::Mutator>(this->memberMutator);

    // The member of a node is created with the member mutator, and must answer differently from existing ones on the archive if there is one.
    GraphBased::NodeGenerator bidNodes;
    if(!this->archive.empty()) {
        bidNodes.addGenerator(Generators::IndividualValueArchiveGenerator(data.get<Evaluation::DataSet>(this->archive), members, mutator));
    } else {
        bidNodes.addGenerator(Generators::IndividualValueGenerator(members, mutator));
    }

    // The destination is an action or, sometimes, one of the current vertices.
    std::vector<std::shared_ptr<const Individual>> currentVertices;
    if(!this->vertices.empty()) {
        const std::vector<std::shared_ptr<Individual>>& roots = *data.get<std::vector<std::shared_ptr<Individual>>>(this->vertices);
        currentVertices = getAllVertices(std::vector<std::shared_ptr<const Individual>>(roots.begin(), roots.end()));
    }
    Generators::NumericUniformGenerator<size_t> actionGenerator(0, tpg->getNbActions() - 1);
    if(currentVertices.empty()) {
        bidNodes.addGenerator(actionGenerator);
    } else {
        Generators::MultiGenerator destination;
        destination.addGenerator(actionGenerator, 1 - this->teamDestinationProbability);
        destination.addGenerator(Generators::ListUniformGenerator<std::shared_ptr<const Individual>>(currentVertices), this->teamDestinationProbability);
        bidNodes.addGenerator(destination);
    }

    // New vertices start with the minimum number of nodes.
    const std::pair<size_t, size_t> range = tpg->getGenotypeConstraint().getRangeAt(0);
    data.set(this->generator, std::make_shared<GraphBased::GenotypeGenerator>(bidNodes, range, std::make_pair(range.first, range.first)));
}

void Evolution::CreateArchiveStep::apply(EvolutionData& data)
{
    // Each answer of the archive is an array with the answer of each member.
    data.set(this->archive, std::make_shared<Evaluation::DataSet>(this->inputRequirements, Dimensions::Requirement(Data::DataType::type<double>({1}))));
}

std::string Evolution::UpdateArchiveStep::details() const
{
    return std::to_string(this->archiveSize) + " samples";
}

Data::DataValue Evolution::UpdateArchiveStep::computeMemberAnswer(const std::vector<Data::DataValue>& inputs, const std::vector<std::shared_ptr<const Individual>>& members)
{
    std::vector<double> answers;
    for(const std::shared_ptr<const Individual>& member: members) {
        answers.push_back(member->execute(inputs).getScalar<double>());
    }
    return Data::DataValue::array1d(answers);
}

void Evolution::UpdateArchiveStep::updateArchive(EvolutionData& data, Evaluation::DataSet& archive) const
{
    while(archive.size() > 0) {
        archive.removeData(0);
    }

    // Distinct inputs measured during the evaluation of the roots, indexed by their hash.
    const std::vector<std::shared_ptr<Individual>>& mutableRoots = *data.get<std::vector<std::shared_ptr<Individual>>>(this->roots);
    const std::vector<std::shared_ptr<const Individual>> roots(mutableRoots.begin(), mutableRoots.end());
    const std::unordered_map<uint64_t, std::shared_ptr<const Individual>> rootIndex = Util::makeIndex(roots);
    std::map<uint64_t, std::vector<Data::DataValue>> allInputs;
    std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>& metricMaps = *data.get<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>(this->metrics);
    for(auto& [id, metricMap]: metricMaps) {
        if(rootIndex.count(id) == 0) {
            continue;
        }
        std::map<uint64_t, const Metrics::InputMetric*> inputMetrics =
            metricMap->getMetricValues<Metrics::InputMetric>(Metrics::InputMetric::staticHash());

        for(const auto& [featureHash, inputMetric]: inputMetrics) {
            for(const std::vector<Data::DataValue>& inputsStep: inputMetric->getInputs()) {
                const uint64_t inputsHash = Data::DataValue::getCombinedHash(inputsStep);
                if(allInputs.find(inputsHash) == allInputs.end()) {
                    std::vector<Data::DataValue> inputsClone;
                    for(const Data::DataValue& input: inputsStep) {
                        inputsClone.push_back(input.clone());
                    }
                    allInputs.insert(std::make_pair(inputsHash, std::move(inputsClone)));
                }
            }
        }
    }

    const Representations::Representation& representation = *data.get<const Representations::Representation>(this->memberRepresentation);
    const std::vector<std::shared_ptr<const Individual>> members = getMembersOf(getAllVertices(roots), representation);
    if(members.empty()) {
        return;
    }

    // Keep random inputs if there are more than the archive can store.
    const bool sampleRandomly = allInputs.size() > this->archiveSize;
    while(!allInputs.empty() && archive.size() < this->archiveSize) {
        std::map<uint64_t, std::vector<Data::DataValue>>::iterator it = allInputs.begin();
        if(sampleRandomly) {
            std::advance(it, data.rng.uniformSample<uint64_t>(0, allInputs.size() - 1));
        }

        Data::DataValue answer = computeMemberAnswer(it->second, members);
        archive.addData(std::move(it->second), std::move(answer));
        allInputs.erase(it);
    }
}

void Evolution::UpdateArchiveStep::updateArchiveOutputs(EvolutionData& data, Evaluation::DataSet& archive) const
{
    if(archive.size() == 0) {
        return;
    }

    const std::vector<std::shared_ptr<Individual>>& roots = *data.get<std::vector<std::shared_ptr<Individual>>>(this->roots);
    const Representations::Representation& representation = *data.get<const Representations::Representation>(this->memberRepresentation);
    const std::vector<std::shared_ptr<const Individual>> members = getMembersOf(getAllVertices(std::vector<std::shared_ptr<const Individual>>(roots.begin(), roots.end())), representation);
    for(size_t idx = 0; idx < archive.size(); idx++) {
        archive.setOutputAt(idx, computeMemberAnswer(archive.getInputsAt(idx), members));
    }
}

void Evolution::UpdateArchiveStep::apply(EvolutionData& data)
{
    const std::shared_ptr<Evaluation::DataSet> archive = data.get<Evaluation::DataSet>(this->archive);

    if(this->isArchiveFixed && data.generation != EvolutionData::initGeneration) {
        this->updateArchiveOutputs(data, *archive);
    } else {
        this->updateArchive(data, *archive);
    }
}

void Evolution::ProtectAggregatedStep::apply(EvolutionData& data)
{
    // A new evolution starts without protected vertices.
    if(data.generation == EvolutionData::initGeneration) {
        data.set(this->protectedVertices, std::make_shared<std::map<uint64_t, std::shared_ptr<Individual>>>());
        data.set(this->aggregators, std::make_shared<std::map<uint64_t, std::set<uint64_t>>>());
        return;
    }
    std::map<uint64_t, std::shared_ptr<Individual>>& protectedVertices = *data.get<std::map<uint64_t, std::shared_ptr<Individual>>>(this->protectedVertices);
    std::map<uint64_t, std::set<uint64_t>>& aggregators = *data.get<std::map<uint64_t, std::set<uint64_t>>>(this->aggregators);

    std::vector<std::shared_ptr<Individual>> roots(*data.get<std::vector<std::shared_ptr<Individual>>>(this->roots));

    // Aggregators still alive are the ones reachable from the roots.
    std::set<uint64_t> alive;
    const std::vector<std::shared_ptr<const Individual>> vertices = getAllVertices(std::vector<std::shared_ptr<const Individual>>(roots.begin(), roots.end()));
    for(const std::shared_ptr<const Individual>& vertex: vertices) {
        alive.insert(vertex->getIndividualID());
    }
    for(auto& [id, aggregatorIDs]: aggregators) {
        for(std::set<uint64_t>::iterator it = aggregatorIDs.begin(); it != aggregatorIDs.end();) {
            it = (alive.count(*it) == 0) ? aggregatorIDs.erase(it) : std::next(it);
        }
    }

    // Vertices without aggregator come back as roots.
    for(std::map<uint64_t, std::set<uint64_t>>::iterator it = aggregators.begin(); it != aggregators.end();) {
        if(it->second.empty()) {
            roots.push_back(protectedVertices.at(it->first));
            protectedVertices.erase(it->first);
            it = aggregators.erase(it);
        } else {
            it++;
        }
    }

    // Roots referenced by another root, and protected vertices referenced by a new root, get a new aggregator.
    std::unordered_map<uint64_t, std::shared_ptr<Individual>> rootIndex;
    for(const std::shared_ptr<Individual>& root: roots) {
        rootIndex.emplace(root->getIndividualID(), root);
    }
    for(const std::shared_ptr<Individual>& root: roots) {
        const std::vector<std::shared_ptr<const Individual>> subVertices = getSubVertices(*root);
        for(const std::shared_ptr<const Individual>& subVertex: subVertices) {
            const uint64_t subID = subVertex->getIndividualID();
            if(subID == root->getIndividualID()) {
                continue;
            }
            if(rootIndex.count(subID) > 0) {
                protectedVertices[subID] = rootIndex.at(subID);
                aggregators[subID].insert(root->getIndividualID());
            } else if(protectedVertices.count(subID) > 0) {
                aggregators[subID].insert(root->getIndividualID());
            }
        }
    }

    // Protected vertices are not roots anymore, they do not take part in the selection.
    std::vector<std::shared_ptr<Individual>> remaining;
    for(const std::shared_ptr<Individual>& root: roots) {
        if(protectedVertices.count(root->getIndividualID()) == 0) {
            remaining.push_back(root);
        }
    }
    std::sort(remaining.begin(), remaining.end(), [](const std::shared_ptr<Individual>& a, const std::shared_ptr<Individual>& b) {
        return a->getIndividualID() < b->getIndividualID();
    });
    data.set(this->roots, std::make_shared<std::vector<std::shared_ptr<Individual>>>(std::move(remaining)));
}
