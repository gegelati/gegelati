#ifndef SELECTION_SELECTOR_H
#define SELECTION_SELECTOR_H

#include <set>
#include <map>
#include <algorithm>

#include "individual.h"
#include "util/named.h"

 namespace Selection {

    /**
     * \brief Class representing the selection mechanism of the evolution algorithm, that can be used either for parents selection, surviving selection or anything else requiring selection.
     */
    class Selector : public Util::Named {

        protected:          
            /// Boolean indicating wether this selection mechanism allows replacement.  
            bool replacement;

        public: 

            /// Default polymorphic destructor
            virtual ~Selector() = default;

            /**
             * \brief Default constructor
             * 
             * \param[in] replacement Boolean indicating wether this selection mechanism allows replacement.
             * \param[in] name name of the selector, used to print and identify it (see Util::Named).
             */
            Selector(bool replacement, std::string name = "Selector") : Util::Named(std::move(name)), replacement{replacement} {};
            
            // Disable copying to avoid accidental copies (use references or pointers instead).
            Selector(const Selector&) = delete;
            Selector& operator=(const Selector&) = delete;

            /**
             * \brief method performing the selection
             * 
             * Selection only relies on the scores: individuals are identified by their ID.
             * 
             * \param[in] fitnessMap the score of each individual, indexed by individual ID.
             * \param[in] nbSelected the number of individuals to select.
             * \param[in] rng required for selecting
             * 
             * \return the IDs of the selected individuals. An ID can appear several times if the selector allows replacement.
             */
            virtual std::vector<uint64_t> select(
                const std::map<uint64_t, double>& fitnessMap,
                size_t nbSelected, RNG::RNG& rng) const = 0;

            /**
             * \brief Static method to obtain fitness in ascending ordered by default
             * 
             * When two individuals have the same fitness, the one with the lower ID (the older) is considered as higher, in both orders.
             * The individuals with a NaN fitness are discarded.
             * 
             * \param[in] fitnessMap map of the score of each individual, indexed by individual ID.
             * \param[in] ascending boolean indicating if the order is ascending or descending, default True for ascending
             * \return pairs of individual ID and score, ordered.
             */
            static std::vector<std::pair<uint64_t, double>> getOrderedFitness(const std::map<uint64_t, double>& fitnessMap, bool ascending = true);

            /// Return true if the same individual can be selected several times.
            bool allowsReplacement() const { return this->replacement; }
    };
};

#endif // SELECTION_SELECTOR_H