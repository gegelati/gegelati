#include "reproduction/crossover.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>

std::string Reproduction::Crossover::getDetails() const
{
    std::ostringstream text;
    text << this->getName() << "(" << this->nbPoints << " point(s), proportion " << this->proportion << (this->mating ? ", mating" : "") << ")";
    return text.str();
}

std::unique_ptr<GraphBased::Genotype> Reproduction::Crossover::crossGenotypes(
    const GraphBased::Genotype& first, const GraphBased::Genotype& second, RNG::RNG& rng) const
{
    if(first.getSize() != second.getSize()) {
        throw std::runtime_error("Reproduction::Crossover::crossGenotypes: the genotypes do not have the same number of node groups");
    }

    std::unique_ptr<GraphBased::Genotype> child = std::make_unique<GraphBased::Genotype>();
    for(size_t idxGroup = 0; idxGroup < first.getSize(); idxGroup++) {
        const GraphBased::NodeGroup* current = &first.getNodeGroup(idxGroup);
        const GraphBased::NodeGroup* other = &second.getNodeGroup(idxGroup);

        // Draw different points, inside both groups. The child switches just before the node of each point, so 0 is not a point.
        const size_t smallestSize = std::min(current->getSize(), other->getSize());
        const size_t nbPositions = (smallestSize > 0) ? smallestSize - 1 : 0;
        std::set<size_t> points;
        while(points.size() < std::min(this->nbPoints, nbPositions)) {
            points.insert(rng.uniformSample<size_t>(1, nbPositions));
        }

        // Copy the nodes, up to the end of the group used after the last point.
        std::unique_ptr<GraphBased::NodeGroup> childGroup = std::make_unique<GraphBased::NodeGroup>();
        for(size_t idxNode = 0; idxNode < current->getSize(); idxNode++) {
            if(points.count(idxNode) > 0) {
                std::swap(current, other);
            }
            childGroup->addNode(current->getNode(idxNode).cloneUniquePtr());
        }
        child->addNodeGroup(std::move(childGroup));
    }
    return child;
}

std::vector<std::shared_ptr<Individual>> Reproduction::Crossover::reproduce(
    std::vector<std::shared_ptr<const Individual>> parents, size_t nbOffspring, RNG::RNG& rng) const
{
    if(parents.empty() && nbOffspring > 0) {
        throw std::runtime_error("Reproduction::Crossover::reproduce: cannot reproduce without parents");
    }

    // Number the different individuals: a parent can be present several times.
    std::map<uint64_t, size_t> numbers;
    for(const std::shared_ptr<const Individual>& parent: parents) {
        const size_t nextNumber = numbers.size();
        numbers.emplace(parent->getIndividualID(), nextNumber);
    }

    // Two parents can reproduce together only if they are in different groups. Without mating, each individual is its own group.
    std::vector<size_t> groups(numbers.size());
    for(size_t idx = 0; idx < groups.size(); idx++) {
        groups[idx] = this->mating ? idx % 2 : idx;
    }
    // With mating, there are two groups of the same size, fathers and mothers, given at random to the individuals.
    if(this->mating) {
        for(size_t idx = groups.size(); idx > 1; idx--) {
            std::swap(groups[idx - 1], groups[rng.uniformSample<size_t>(0, idx - 1)]);
        }
    }
    std::vector<size_t> parentGroups;
    for(const std::shared_ptr<const Individual>& parent: parents) {
        parentGroups.push_back(groups[numbers.at(parent->getIndividualID())]);
    }

    // The first offspring are created by crossover, the others are copies.
    const size_t nbCrossed = (numbers.size() > 1) ? static_cast<size_t>(std::llround(this->proportion * nbOffspring)) : 0;
    std::vector<std::shared_ptr<Individual>> offspring;
    offspring.reserve(nbOffspring);
    for(size_t idx = 0; idx < nbOffspring; idx++) {
        const size_t idxFirst = rng.uniformSample<size_t>(0, parents.size() - 1);
        const Individual& first = *parents[idxFirst];
        offspring.push_back(first.cloneSharedPtr());
        offspring.back()->setParentIDs({first.getIndividualID()});

        if(idx < nbCrossed) {
            // Draw the second parent among the ones that can reproduce with the first.
            std::vector<size_t> candidates;
            for(size_t idxParent = 0; idxParent < parents.size(); idxParent++) {
                if(parentGroups[idxParent] != parentGroups[idxFirst]) {
                    candidates.push_back(idxParent);
                }
            }
            const Individual& second = *parents[candidates[rng.uniformSample<size_t>(0, candidates.size() - 1)]];
            offspring.back()->setGenotype(this->crossGenotypes(first.getGenotype(), second.getGenotype(), rng));
            offspring.back()->setParentIDs({first.getIndividualID(), second.getIndividualID()});
        }
    }
    return offspring;
}
