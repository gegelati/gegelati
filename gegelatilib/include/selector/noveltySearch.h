

#ifndef NOVELTY_SEARCH_SELECTOR_H
#define NOVELTY_SEARCH_SELECTOR_H

#include <array>

#include "selector/selector.h"
#include "selector/mapElites/mapElitesSelectionMetrics.h"

#include "util/genericComparator.h"

namespace Selector {

    /**
     * \brief Class for Novelty Search with Local Competition
     */
    class NoveltySearch : public Selector
    {
      protected:

        /// @brief The number of neighbors.
        size_t nbNeighbors = 0; 
        /// @brief shared ptr of the descirptor
        std::shared_ptr<const MapElites::MapElitesDescriptor> descriptor = nullptr;


      public:
        /**
         * \brief Constructor for Selector.
         *
         * \param[in] graph shared pointer of the graph on which the selection
         * is done.
         * \param[in] params parameters used by the Selector.
         */
        NoveltySearch(std::shared_ptr<TPG::TPGGraph> graph,
                 const Learn::LearningParameters& params)
            : Selector{graph, params}
        {
        }

        /**
         * \brief Set the number of neighbors
         */
        void setNbNeighbors(size_t nbNeighbors) {
          this->nbNeighbors = nbNeighbors;
        }

        /**
         * \brief Set the descriptor
         */
        void setDescriptor(std::shared_ptr<const MapElites::MapElitesDescriptor> descriptor) {
          this->descriptor = descriptor;
        }

        /**
         * \brief Compute the descriptor distances;
         * 
         * \param[in,out] results a multimap containing root TPGVertex
         * associated to their score during an evaluation.
         */
        virtual std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>> computeDistances(
          const std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results) const;

        /**
         * \brief compute the N nearest neighbors of every vertex based on the distances matrix.
         * 
         * \param[in] distances the distances matrix
         * \param[in] nbNeighbors the N nearest neighbor
         */
        virtual std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>> computeNeighbors(
          const std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>>& distances, size_t nbNeighbors) const;

        /**
         * \brief Compute the novelty score of each individual based on the distances to the compute nearest neighbors
         * 
         * Return list of vertices with ascending order
         */
        std::vector<std::pair<const TPG::TPGVertex*, double>> computeNoveltyScores(
            const std::map<const TPG::TPGVertex*, std::map<const TPG::TPGVertex*, double, UniqueLess<TPG::TPGVertex>>, UniqueLess<TPG::TPGVertex>>& distances,
            const std::map<const TPG::TPGVertex*, std::vector<const TPG::TPGVertex*>, UniqueLess<TPG::TPGVertex>>& neighbors) const;

        /**
         * \brief Performs the actual truncation selection with the equivalent ranks computed.
         * 
         * \param[in,out] results a multimap containing root TPGVertex
         * associated to their score during an evaluation.
         * \param[in] computedRanks equivalent ranks computed, should be in ascending order.
         */
        void truncationSelection(std::multimap<std::shared_ptr<Learn::EvaluationResult>, const TPG::TPGVertex*>& results,
          const std::vector<const TPG::TPGVertex*>& computedRanks);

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

        /**
         * Specialization of createSelectionMetrics
         *
         * Creates and return an instance of MapElitesSelectionMetrics
         */
        virtual std::shared_ptr<SelectionMetrics> createSelectionMetrics() override;

    };
}; // namespace Selector

#endif // NSLC_SELECTION_H