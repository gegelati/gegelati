#include "selector/NoveltySearch.h"

std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> Selector::NoveltySearch::computeDistances(
          const std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results) const
{
    std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances;
    for(const auto& pairX: results) {
        // Get values for X
        const TPG::TPGVertex* rootX = pairX.second;
        auto metricsX = std::dynamic_pointer_cast<MapElites::MapElitesSelectionMetrics>(
                pairX.first->getSelectionMetrics());

        std::vector<double> valuesX(
            metricsX->getMapDescriptors().at(this->descriptor));

        std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>> xMap;
        for(const auto& pairY: results) {
            // Get values for Y
            const TPG::TPGVertex* rootY = pairY.second;
            if(rootY == rootX) {
                continue;
            }
            
            auto metricsY = std::dynamic_pointer_cast<MapElites::MapElitesSelectionMetrics>(
                pairY.first->getSelectionMetrics());
                
            std::vector<double> valuesY(
                metricsY->getMapDescriptors().at(this->descriptor));
            
            double distance = 0.0;
            for(size_t idx = 0; idx < valuesX.size(); idx++) {
                distance += std::pow(valuesX.at(idx) - valuesY.at(idx), 2);
            }
            distance = std::sqrt(distance);

            xMap.insert(std::make_pair(rootY, distance));
        }
        distances.insert(std::make_pair(rootX, xMap));
    }
    return distances;
}

std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>> Selector::NoveltySearch::computeNeighbors(
    const std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>>& distances,
    size_t nbNeighbors) const
{
    std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>> neighbors;

    for(const auto& pairX : distances) {
        const TPG::TPGVertex* rootX = pairX.first;
        const auto& distancesX = pairX.second;

        // Sort vertices by distance from X.
        std::vector<std::pair<const TPG::TPGVertex*, double>> sortedDistances(
            distancesX.begin(), distancesX.end());

        std::sort( sortedDistances.begin(), sortedDistances.end(),
                [](const auto& a, const auto& b) {
                    return a.second < b.second;
        });

        std::vector<const TPG::TPGVertex*> xNeighbors;
        for(size_t i = 0; i < nbNeighbors; ++i) {
            xNeighbors.push_back(sortedDistances[i].first);
        }

        neighbors.insert(std::make_pair(rootX, xNeighbors));
    }

    return neighbors;
}

std::vector<std::pair<const TPG::TPGVertex*, double>> Selector::NoveltySearch::computeNoveltyScores(
    const std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>>& distances,
    const std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>>& neighbors) const
{
    std::vector<std::pair<const TPG::TPGVertex*, double>> noveltyScores;

    for(const auto& [rootX, xNeighbors] : neighbors) {

        double novelty = 0.0;

        for(const auto* rootY : xNeighbors) {
            novelty += distances.at(rootX).at(rootY);
        }

        if(!xNeighbors.empty()) {
            novelty /= static_cast<double>(xNeighbors.size());
        }

        noveltyScores.emplace_back(rootX, novelty);
    }
    std::sort(noveltyScores.begin(), noveltyScores.end(), [](const std::pair<const TPG::TPGVertex*, double>& a, const std::pair<const TPG::TPGVertex*, double>& b) {
        return a.second > b.second;
    });

    return noveltyScores;
}

void Selector::NoveltySearch::truncationSelection(std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results,
                                                 const std::vector<const TPG::TPGVertex*>& computedRanks)
{
    // Estimate the number of expected roots to delete
    size_t nbExpectedRoots = (size_t)floor(this->params.selection.truncation.ratioDeletedRoots * (double)results.size());

    std::set<const TPG::TPGVertex*> erased(computedRanks.rbegin(), computedRanks.rbegin() + nbExpectedRoots);

    for(auto it = results.begin(); it != results.end();) {
        if(erased.find(it->second) != erased.end()) {
            graph->removeVertex(*it->second);
            this->resultsPerRoot.erase(it->second);
            it = results.erase(it);
        } else {
            it++;
        }
    }
}

void Selector::NoveltySearch::doSelection(std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results, Mutator::RNG& rng)
{
    if(this->nbNeighbors == 0 || this->descriptor == nullptr) {
        throw std::runtime_error("Selector::NoveltySearch::doSelection: Should have set nbNeighbors and/or descriptor.");
    }

    std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances = this->computeDistances(results);

    std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>> neighbors = this->computeNeighbors(distances, this->nbNeighbors);

    std::vector<std::pair<const TPG::TPGVertex*, double>> noveltyScores = this->computeNoveltyScores(distances, neighbors);
    std::vector<const TPG::TPGVertex*> noveltyRank;
    for(const auto& pair: noveltyScores) {
        noveltyRank.push_back(pair.first);
    }
    this->truncationSelection(results, noveltyRank);
}

std::shared_ptr<Selector::SelectionMetrics> Selector::NoveltySearch::createSelectionMetrics()
{
    if (this->descriptor == nullptr) {
        throw std::runtime_error(
            "No Descriptors have been added to NSLC!");
    }
    if (!this->descriptor->isInit()) {
        throw std::runtime_error("A descriptor is not initialized");
    }

    std::vector<std::shared_ptr<const MapElites::MapElitesDescriptor>> descriptors{this->descriptor};
    return std::make_shared<MapElites::MapElitesSelectionMetrics>(descriptors);
}