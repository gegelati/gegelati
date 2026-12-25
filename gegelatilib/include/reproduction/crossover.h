#ifndef REPRODUCTION_CROSSOVER_H
#define REPRODUCTION_CROSSOVER_H

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "reproduction/reproducer.h"

namespace Reproduction {

    /**
     * \brief Reproducer creating the offspring by mixing the nodes of two parents (n-point crossover).
     *
     * Only a proportion of the offspring is created by crossover, the others are copies of a random parent, as with Replicator.
     *
     * With mating, the different parents are split at random into two halves, the fathers and the mothers, at each reproduction. Each crossover
     * then uses a father and a mother: two fathers never reproduce together.
     */
    class Crossover : public Reproducer
    {
    protected:

        /// Number of points where the child switches from one parent to the other, in each node group.
        size_t nbPoints;

        /// Proportion of the offspring created by crossover, between 0 and 1.
        double proportion;

        /// Whether the parents are split into fathers and mothers.
        bool mating;

    public:

        /// Default polymorphic destructor
        virtual ~Crossover() = default;

        // Disable copying to avoid accidental copies (use references or pointers instead).
        Crossover(const Crossover&) = delete;
        Crossover& operator=(const Crossover&) = delete;

        /**
         * \brief Main Crossover constructor.
         *
         * \param[in] nbPoints number of points where the child switches from one parent to the other, in each node group.
         * \param[in] proportion proportion of the offspring created by crossover, between 0 and 1. The number of offspring is rounded.
         * \param[in] mating if true, the parents are split into fathers and mothers, and two parents of the same half never reproduce together.
         * If false, any two different parents can.
         * \param[in] name name of the reproducer, used to print and identify it (see Util::Named).
         * \throw std::runtime_error if there is no point, or if the proportion is not between 0 and 1.
         */
        explicit Crossover(size_t nbPoints = 1, double proportion = 1.0, bool mating = true, std::string name = "Crossover")
            : Reproducer(std::move(name)), nbPoints{nbPoints}, proportion{proportion}, mating{mating}
        {
            if(nbPoints == 0) {
                throw std::runtime_error("Reproduction::Crossover: nbPoints must be at least 1");
            }
            if(!(proportion >= 0.0 && proportion <= 1.0)) {
                throw std::runtime_error("Reproduction::Crossover: the proportion must be between 0 and 1");
            }
        }

        /// Inherited from Named, adds the settings of the crossover.
        virtual std::string getDetails() const override;

        /// Return the number of points where the child switches from one parent to the other.
        size_t getNbPoints() const { return this->nbPoints; }

        /// Return the proportion of the offspring created by crossover.
        double getProportion() const { return this->proportion; }

        /// Return true if the parents are split into fathers and mothers.
        bool isMating() const { return this->mating; }

        /**
         * \brief Create a genotype by mixing the nodes of two genotypes.
         *
         * Each node group is crossed separately. The child takes the nodes of the first genotype, and switches to the other genotype at each
         * point. The points are at the same positions in both genotypes, so each group of the child has the size of the group of one of them.
         * If a group is too small for the number of points, every position is a point. A group with a single node is copied from the first.
         *
         * \param[in] first the genotype giving the first nodes of each group.
         * \param[in] second the other genotype.
         * \param[in] rng Random Number Generator.
         * \throw std::runtime_error if the genotypes do not have the same number of groups.
         */
        virtual std::unique_ptr<GraphBased::Genotype> crossGenotypes(
            const GraphBased::Genotype& first, const GraphBased::Genotype& second, RNG::RNG& rng) const;

        /**
         * \brief Create offspring by crossover, then copies for the rest of them.
         *
         * If all the parents are the same individual, there is no crossover: every offspring is a copy.
         *
         * \param[in] parents the parents reproduced. A parent present several times is used more often.
         * \param[in] nbOffspring the number of offspring created.
         * \param[in] rng Random Number Generator.
         * \return the offspring, in creation order.
         * \throw std::runtime_error if there are no parents.
         */
        virtual std::vector<std::shared_ptr<Individual>> reproduce(
            std::vector<std::shared_ptr<const Individual>> parents, size_t nbOffspring, RNG::RNG& rng) const override;
    };
}; // namespace Reproduction

#endif // REPRODUCTION_CROSSOVER_H
