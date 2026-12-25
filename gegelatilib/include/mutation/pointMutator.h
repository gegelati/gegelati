
#ifndef MUTATION_POINT_MUTATOR_H
#define MUTATION_POINT_MUTATOR_H

#include <vector>
#include <string>
#include <array>
#include <set>

#include "mutation/mutator.h"


 namespace Mutation {
    /**
     * \brief Mutator changing random values of the nodes, and adding or removing random nodes.
     */
    class PointMutator : public Mutator
    {
    protected:

        /// @brief Probability of mutating a node.
        double pMutateNode;

        /// @brief Probability of adding a node to the group if the generator allows it.
        double pAddNode;

        /// @brief Probability of removing a node to the group if the generator allows it.
        double pRemoveNode;

        /// @brief Probability of swapping two nodes of the same group.
        double pSwapNodes;

    public:

        /// Default polymorphic destructor
        virtual ~PointMutator() = default;

        // Disable copying to avoid accidental copies (use references or pointers instead).
        PointMutator(const PointMutator&) = delete;
        PointMutator& operator=(const PointMutator&) = delete;
    
        /**
         * \brief Main Mutation constructor.
         * 
         * \param[in] pMutateNode Probability of mutating a node.
         * \param[in] pAddNode Probability of adding a node to the group if the generator allows it.
         * \param[in] pRemoveNode Probability of removing a node to the group if the generator allows it.
         * \param[in] pSwapNodes Probability of swapping two nodes of the same group.
         * \param[in] name name of the mutator, used to print and identify it (see Util::Named).
         */
        PointMutator(double pMutateNode, double pAddNode = 0.0, double pRemoveNode = 0.0, double pSwapNodes = 0.0, std::string name = "PointMutator")
            : Mutator(std::move(name)), pMutateNode{pMutateNode}, pAddNode{pAddNode}, pRemoveNode{pRemoveNode}, pSwapNodes{pSwapNodes} {};

        /// Inherited from Named, adds the probabilities of the mutations.
        virtual std::string getDetails() const override;

        /// Return the probability of mutating a node.
        double getPMutateNode() const { return this->pMutateNode; }

        /// Return the probability of adding a node to the group if the generator allows it.
        double getPAddNode() const { return this->pAddNode; }

        /// Return the probability of removing a node to the group if the generator allows it.
        double getPRemoveNode() const { return this->pRemoveNode; }

        /// Return the probability of swapping two nodes of the same group.
        double getPSwapNodes() const { return this->pSwapNodes; }


        /**
         * \brief Mutate a GPNode in place.
         *
         * \param[in,out] node the node to mutate.
         * \param[in] nodeGenerator node Generator of the node
         * \param[in] rng Random Number Generator used in the mutation process.
         */
        virtual void mutateNode(GraphBased::GPNode& node, const GraphBased::NodeGenerator& nodeGenerator, RNG::RNG& rng) const override;

        /**
         * \brief Add a node to the current genotype group of nodes
         */
        virtual void addNode(
            GraphBased::NodeGroup &mutatedGroup, size_t idxNodeGroup, const GraphBased::NodeGenerator& nodeGenerator, RNG::RNG& rng) const;

        /**
         * \brief Remove a node from the current genotype group of nodes
         */
        virtual void removeNode(
            GraphBased::NodeGroup &mutatedGroup, size_t idxNodeGroup, RNG::RNG& rng) const;

        /**
         * \brief swap two nodes location from the current genotype group of nodes
         */
        virtual void swapNodes(
            GraphBased::NodeGroup &mutatedGroup, size_t idxNodeGroup, RNG::RNG& rng) const;

        /**
         * \brief return a mutated copy of a Genotype.
         *
         * \param[in] genotype the genotype to mutate, unchanged.
         * \param[in] genotypeGenerator genotype Generator of the genotype
         * \param[in] rng Random Number Generator used in the mutation process.
         */
        virtual std::unique_ptr<GraphBased::Genotype> mutateGenotype(const GraphBased::Genotype& genotype, const GraphBased::GenotypeGenerator& genotypeGenerator, RNG::RNG& rng) const override;

    };
}; // namespace Mutation

#endif // MUTATION_POINT_MUTATOR_H
