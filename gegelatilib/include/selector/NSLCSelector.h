

#ifndef NSLC_SELECTOR_H
#define NSLC_SELECTOR_H

#include <array>

#include "selector/noveltySearch.h"

namespace Selector {

    /**
     * \brief Class for Novelty Search with Local Competition
     */
    class NSLCSelector : public NoveltySearch
    {
      protected:


      public:
        /**
         * \brief Constructor for Selector.
         *
         * \param[in] nbNeighbors The number of neighbors.
         * \param[in] descriptor shared ptr of the descirptor
         * \param[in] graph shared pointer of the graph on which the selection
         * is done.
         * \param[in] params parameters used by the Selector.
         */
        NSLCSelector(size_t nbNeighbors, std::shared_ptr<const MapElites::MapElitesDescriptor> descriptor, std::shared_ptr<TPG::TPGGraph> graph,
                 const Learn::LearningParameters& params)
            : NoveltySearch{nbNeighbors, descriptor, graph, params}
        {
        }

        /**
         * \brief Compute the local competition scores of each individual. 
         * 
         * The the score is an integer between 0 and N, where N is the nearest neighbor, representing to how many neighbor the individual has a better fitness.
         * It is then divided by N to have a value between 0 and 1
         */
        std::vector<std::pair<const TPG::TPGVertex*, double>> computeLCScores(
            const std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results,
            const std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>>& neighbors) const;

        /**
         * \brief Compute the pareto front for the NSGA2 rank assignment based on both novelty and local competition scores.
         * 
         * \param[in] scores score of novelty and local competition combined
         */
        std::vector<std::vector<const TPG::TPGVertex*>> computeParetoFronts(
          const std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>>& scores) const;

        /**
         * \brief compute the scores of each individual under NSGA2 based on the computed paretoFronts and the novelty and local competition scores.
         * 
         * \param[in] paretoFronts the computed paretoFronts
         * \param[in] scores score of novelty and local competition combined
         */
        std::vector<const TPG::TPGVertex*> computeCrowdingDistancesScores(
          const std::vector<std::vector<const TPG::TPGVertex*>>& paretoFronts,
          const std::map<const TPG::TPGVertex*, std::array<double, 2>, UniqueLess<TPG::TPGVertex>>& scores) const;

        /**
         * \brief Removes from the TPGGraph the root TPGVertex.
         *
         * The given multimap is updated by removing entries corresponding to
         * decimated vertices.
         *
         * The resultsPerRoot attribute is updated to remove results associated
         * to removed vertices.
         *
         * \param[in,out] results a multimap containing root TPGVertex
         * associated to their score during an evaluation.
         * \param[in] rng Random Number Generator used in the mutation process.
         */
        virtual void doSelection(
            std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results,
            Mutator::RNG& rng) override;

    };
}; // namespace Selector

#endif // NSLC_SELECTION_H