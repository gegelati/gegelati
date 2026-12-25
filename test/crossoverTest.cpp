#include <gtest/gtest.h>

#include <map>
#include <set>

#include "learn/fakeRepresentation.h"
#include "reproduction/crossover.h"

class CrossoverTest : public ::testing::Test
{
  protected:
    RNG::RNG rng;

    // Return a genotype with one group per size, whose nodes hold the given value and their position.
    std::unique_ptr<GraphBased::Genotype> makeGenotype(double value, const std::vector<size_t>& sizes)
    {
        std::unique_ptr<GraphBased::Genotype> genotype = std::make_unique<GraphBased::Genotype>();
        for(const size_t size: sizes) {
            std::unique_ptr<GraphBased::NodeGroup> group = std::make_unique<GraphBased::NodeGroup>();
            for(size_t idx = 0; idx < size; idx++) {
                group->addNode(std::make_unique<GraphBased::GPNode>(std::vector<double>{value, static_cast<double>(idx)}));
            }
            genotype->addNodeGroup(std::move(group));
        }
        return genotype;
    }

    // Return different individuals, whose nodes hold the position of the individual.
    std::vector<std::shared_ptr<const Individual>> makeParents(size_t nbParents)
    {
        std::shared_ptr<Representations::FakeRepresentation> representation = std::make_shared<Representations::FakeRepresentation>();
        std::vector<std::shared_ptr<const Individual>> parents;
        for(size_t idx = 0; idx < nbParents; idx++) {
            parents.push_back(std::make_shared<Individual>(representation, this->makeGenotype(static_cast<double>(idx), {6})));
        }
        return parents;
    }

    // Return the number of times the nodes of a group switch from one parent to the other, and check that they kept their position.
    size_t countSwitches(const GraphBased::NodeGroup& group)
    {
        size_t nbSwitches = 0;
        for(size_t idx = 0; idx < group.getSize(); idx++) {
            EXPECT_EQ(group.getNode(idx).getValue(1).getScalar<double>(), static_cast<double>(idx));
            if(idx > 0 && group.getNode(idx).getValue(0).getScalar<double>() != group.getNode(idx - 1).getValue(0).getScalar<double>()) {
                nbSwitches++;
            }
        }
        return nbSwitches;
    }
};

TEST_F(CrossoverTest, crossGenotypes)
{
    const std::unique_ptr<GraphBased::Genotype> first = this->makeGenotype(1.0, {5, 4, 1});
    const std::unique_ptr<GraphBased::Genotype> second = this->makeGenotype(2.0, {8, 4, 1});

    for(const size_t nbPoints: {1, 2, 3}) {
        const Reproduction::Crossover crossover(nbPoints);
        for(size_t idx = 0; idx < 50; idx++) {
            const std::unique_ptr<GraphBased::Genotype> child = crossover.crossGenotypes(*first, *second, rng);
            ASSERT_EQ(child->getSize(), 3U);
            // The end of the child comes from the second genotype if the number of points is odd.
            EXPECT_EQ(child->getNodeGroup(0).getSize(), (nbPoints % 2 == 1) ? 8U : 5U);
            EXPECT_EQ(child->getNodeGroup(1).getSize(), 4U);
            for(size_t idxGroup = 0; idxGroup < 2; idxGroup++) {
                EXPECT_EQ(child->getNodeGroup(idxGroup).getNode(0).getValue(0).getScalar<double>(), 1.0);
                EXPECT_EQ(this->countSwitches(child->getNodeGroup(idxGroup)), nbPoints);
            }
            EXPECT_TRUE(child->getNodeGroup(2) == first->getNodeGroup(2)) << "A single node is copied from the first genotype";
        }
    }

    // More points than positions: the child switches at each node.
    const std::unique_ptr<GraphBased::Genotype> child = Reproduction::Crossover(100).crossGenotypes(*first, *second, rng);
    EXPECT_EQ(this->countSwitches(child->getNodeGroup(1)), 3U);

    // Empty group, then different numbers of groups.
    EXPECT_EQ(Reproduction::Crossover().crossGenotypes(*this->makeGenotype(1.0, {0}), *this->makeGenotype(2.0, {3}), rng)->getFullSize(), 0U);
    EXPECT_THROW(Reproduction::Crossover().crossGenotypes(*first, *this->makeGenotype(2.0, {5}), rng), std::runtime_error);
}

TEST_F(CrossoverTest, proportion)
{
    const std::vector<std::shared_ptr<const Individual>> parents = this->makeParents(4);
    const std::map<double, size_t> expected{{0.0, 0}, {0.25, 3}, {0.7, 7}, {1.0, 10}};
    for(const std::pair<const double, size_t>& entry: expected) {
        const std::vector<std::shared_ptr<Individual>> offspring = Reproduction::Crossover(1, entry.first).reproduce(parents, 10, rng);
        ASSERT_EQ(offspring.size(), 10U);
        size_t nbCrossed = 0;
        for(const std::shared_ptr<Individual>& child: offspring) {
            // A child has the nodes of its two parents, a copy the ones of its single parent.
            const size_t nbParents = child->getParentIDs().size();
            ASSERT_TRUE(nbParents == 1 || nbParents == 2);
            EXPECT_EQ(this->countSwitches(child->getGenotype().getNodeGroup(0)), nbParents - 1);
            nbCrossed += (nbParents == 2);
        }
        EXPECT_EQ(nbCrossed, entry.second) << "Proportion " << entry.first;
    }
}

TEST_F(CrossoverTest, mating)
{
    // The first individual is present several times.
    std::vector<std::shared_ptr<const Individual>> parents = this->makeParents(6);
    parents.push_back(parents.front());
    parents.push_back(parents.front());

    for(const bool mating: {true, false}) {
        std::map<uint64_t, std::set<uint64_t>> partners;
        for(const std::shared_ptr<Individual>& child: Reproduction::Crossover(1, 1.0, mating).reproduce(parents, 2000, rng)) {
            ASSERT_EQ(child->getParentIDs().size(), 2U);
            const uint64_t first = child->getParentIDs().at(0);
            const uint64_t second = child->getParentIDs().at(1);
            ASSERT_NE(first, second) << "An individual does not reproduce with itself";
            partners[first].insert(second);
            partners[second].insert(first);
        }
        ASSERT_EQ(partners.size(), 6U);
        for(const std::pair<const uint64_t, std::set<uint64_t>>& entry: partners) {
            // With mating, each individual reproduces with the 3 of the other half, which all have the same partners.
            EXPECT_EQ(entry.second.size(), mating ? 3U : 5U);
            if(mating) {
                for(const uint64_t partner: entry.second) {
                    EXPECT_EQ(partners.at(partner), partners.at(*entry.second.begin()));
                }
            }
        }
    }
}

TEST_F(CrossoverTest, limitCases)
{
    // The same individual several times: only copies.
    std::vector<std::shared_ptr<const Individual>> parents = this->makeParents(1);
    parents.push_back(parents.front());
    for(const std::shared_ptr<Individual>& child: Reproduction::Crossover().reproduce(parents, 5, rng)) {
        EXPECT_EQ(child->getParentIDs(), (std::vector<uint64_t>{parents.front()->getIndividualID()}));
        EXPECT_TRUE(child->getGenotype() == parents.front()->getGenotype());
    }

    EXPECT_THROW(Reproduction::Crossover().reproduce({}, 1, rng), std::runtime_error);
    EXPECT_TRUE(Reproduction::Crossover().reproduce({}, 0, rng).empty());
    EXPECT_THROW(Reproduction::Crossover(0), std::runtime_error);
    EXPECT_THROW(Reproduction::Crossover(1, -0.1), std::runtime_error);
    EXPECT_THROW(Reproduction::Crossover(1, 1.1), std::runtime_error);
}
