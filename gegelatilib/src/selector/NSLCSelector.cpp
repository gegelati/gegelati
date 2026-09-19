#include "selector/NSLCSelector.h"


std::vector<std::pair<const TPG::TPGVertex*, double>> Selector::NSLCSelector::computeLCScores(
            const std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results,
            const std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>>& neighbors) const
{
    // First compute raw scores;
    std::map<const TPG::TPGVertex*, double> rawScores;
    for(const auto& pair: results) {
        rawScores.insert({pair.second, pair.first->getSelectionMetrics()->getScore()});
    }

    std::vector<std::pair<const TPG::TPGVertex*, double>> LCScores;

    for(const auto& [rootX, xNeighbors] : neighbors) {
        double LC = 0.0;
        double scoreX = rawScores.at(rootX);

        for(const auto* rootY : xNeighbors) {
            LC += scoreX > rawScores.at(rootY);
        }

        if(!xNeighbors.empty()) {
            LC /= static_cast<double>(xNeighbors.size());
        }
        
        LCScores.emplace_back(rootX, LC);
    }
    std::sort(LCScores.begin(), LCScores.end(), [](const std::pair<const TPG::TPGVertex*, double>& a, const std::pair<const TPG::TPGVertex*, double>& b) {
        return a.second > b.second;
    });

    return LCScores;    
}

std::vector<std::vector<const TPG::TPGVertex*>> Selector::NSLCSelector::computeParetoFronts(
    const std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> & scores)  const
{

    // For each vertex, store the vertices it dominates and how many dominate it.
    std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>> dominated;

    for(const auto& [x, scoreX] : scores) {
        for(const auto& [y, scoreY] : scores) {
            if(x == y)
                continue;

            const bool xDominatesY =
                scoreX[0] >= scoreY[0] && scoreX[1] >= scoreY[1] &&
                (scoreX[0] > scoreY[0] || scoreX[1] > scoreY[1]);

            if(xDominatesY)
                dominated[x].push_back(y);
        }
    }

    // Count how many vertices dominate each vertex.
    std::map<const TPG::TPGVertex*, size_t, UniqueLess<TPG::TPGVertex>> dominationCount;
    for(const auto& [x, _] : scores) {   
        dominationCount[x] = 0;
    }

    for(const auto& [x, vertices] : dominated) {
        for(const auto* y : vertices) {
            dominationCount[y]++;
        }
    }

    std::vector<std::vector<const TPG::TPGVertex*>> fronts;
    std::vector<const TPG::TPGVertex*> currentFront;

    currentFront.reserve(dominationCount.size());

    // Initial front.
    for (const auto& [x, count] : dominationCount) {
        if (count == 0) {
            currentFront.push_back(x);
        }
    }

    while (!currentFront.empty()) {
        fronts.push_back(std::move(currentFront));
        currentFront.clear();

        for (const auto* x : fronts.back()) {
            for (const auto* y : dominated[x]) {
                if (--dominationCount[y] == 0) {
                    currentFront.push_back(y);
                }
            }
        }
    }
    return fronts;
}


std::vector<const TPG::TPGVertex*> Selector::NSLCSelector::computeCrowdingDistancesScores(
    const std::vector<std::vector<const TPG::TPGVertex*>>& paretoFronts,
    const std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>>& scores) const
{
    std::vector<const TPG::TPGVertex*> nsga2Ranks;

    for(const std::vector<const TPG::TPGVertex*>& front : paretoFronts) {

        std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>> crowdingDistances;

        for(const TPG::TPGVertex* vertex : front) {
            crowdingDistances[vertex] = 0.0;
        }

        for(size_t objective = 0; objective < 2; ++objective) {

            std::vector<const TPG::TPGVertex*> sortedFront(front);

            std::sort(sortedFront.begin(), sortedFront.end(),
                      [&](const TPG::TPGVertex* left, const TPG::TPGVertex* right) {
                      return scores.at(left)[objective] < scores.at(right)[objective];
            });

            const double minimumValue = scores.at(sortedFront.front())[objective];
            const double maximumValue = scores.at(sortedFront.back())[objective];

            // Boundary points are always preserved by NSGA-II.
            crowdingDistances[sortedFront.front()] = std::numeric_limits<double>::infinity();
            crowdingDistances[sortedFront.back()] = std::numeric_limits<double>::infinity();

            if(maximumValue == minimumValue) {
                continue;
            }

            for(size_t index = 1; index + 1 < sortedFront.size(); ++index) {
                const double previousValue = scores.at(sortedFront[index - 1])[objective];
                const double nextValue = scores.at(sortedFront[index + 1])[objective];

                crowdingDistances[sortedFront[index]] += (nextValue - previousValue) / (maximumValue - minimumValue);
            }
        }

        // Larger crowding distance gets a better score.
        std::vector<std::pair<const TPG::TPGVertex*, double>> crowdingDistancesOrdered(crowdingDistances.begin(), crowdingDistances.end());
        std::sort(crowdingDistancesOrdered.begin(), crowdingDistancesOrdered.end(),
                  [](const std::pair<const TPG::TPGVertex*, double>& left, const std::pair<const TPG::TPGVertex*, double>& right) {
                  return left.second > right.second;
        });

        for(size_t index = 0; index < crowdingDistancesOrdered.size(); ++index) {
            nsga2Ranks.push_back(crowdingDistancesOrdered[index].first);
        }
    }

    return nsga2Ranks;
}

void Selector::NSLCSelector::doSelection(std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results, Mutator::RNG& rng)
{
    if(this->nbNeighbors == 0 || this->descriptor == nullptr) {
        throw std::runtime_error("Selector::NoveltySearch::doSelection: Should have set nbNeighbors and/or descriptor.");
    }

    std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> distances = this->computeDistances(results);

    std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>> neighbors = this->computeNeighbors(distances, this->nbNeighbors);

    std::vector<std::pair<const TPG::TPGVertex*, double>> noveltyScores = this->computeNoveltyScores(distances, neighbors);

    std::vector<std::pair<const TPG::TPGVertex*, double>> localCompetitionScores = this->computeLCScores(results, neighbors);

    // Store novelty and local competition for each vertex.
    std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>> scores;
    for(size_t idx = 0; idx < noveltyScores.size(); idx++) {
        scores[noveltyScores.at(idx).first][0] = noveltyScores.at(idx).second;
        scores[localCompetitionScores.at(idx).first][1] = localCompetitionScores.at(idx).second;
    }
    std::vector<std::vector<const TPG::TPGVertex*>> paretoFronts = this->computeParetoFronts(scores);

    std::vector<const TPG::TPGVertex*> nsga2Ranks = this->computeCrowdingDistancesScores(paretoFronts, scores);   

    this->truncationSelection(results, nsga2Ranks);
}