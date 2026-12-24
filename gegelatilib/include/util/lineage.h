#ifndef UTIL_LINEAGE_H
#define UTIL_LINEAGE_H

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "individual.h"

namespace Util {

    /**
     * \brief Family tree of the living individuals and of their ancestors.
     *
     * An individual can have several parents (see Individual::getParentIDs), all with a lower ID than its own.
     */
    class Lineage {
        protected:
            /// IDs of the parents of each individual, by ID: the parents of an individual are always before it.
            std::map<uint64_t, std::vector<uint64_t>> parents;

        public:
            /**
             * \brief Add the new living individuals, and remove the dead ones without living descendant.
             *
             * It must be called at each generation, so that the parents of the new individuals are still in the tree.
             *
             * \param[in] livingIndividuals all the living individuals, new or not.
             */
            void update(const std::vector<std::shared_ptr<const Individual>>& livingIndividuals);

            /**
             * \brief Return the distance from an individual to each individual of the tree, by ID.
             *
             * The distance is the number of reproductions through their closest common ancestor (e.g. 1 for a parent and its child, 2 for two
             * siblings), infinity without common ancestor.
             *
             * \param[in] individualID ID of an individual of the tree.
             * \throw std::out_of_range if the individual is not in the tree.
             */
            std::map<uint64_t, double> getDistances(uint64_t individualID) const;
    };

}; // namespace Util

#endif // UTIL_LINEAGE_H
