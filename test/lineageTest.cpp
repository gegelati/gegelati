#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "generators/closestRelativeGenerator.h"
#include "learn/fakeRepresentation.h"
#include "selection/truncationSelector.h"
#include "util/lineage.h"

class LineageTest : public ::testing::Test
{
  protected:
    // Family: founder -> parent -> (child1 -> grandchild, child2), and a stranger.
    std::shared_ptr<const Representations::Representation> rep = std::make_shared<Representations::FakeRepresentation>();
    std::shared_ptr<const Individual> founder = makeIndividual({});
    std::shared_ptr<const Individual> stranger = makeIndividual({});
    std::shared_ptr<const Individual> parent = makeIndividual({founder});
    std::shared_ptr<const Individual> child1 = makeIndividual({parent});
    std::shared_ptr<const Individual> child2 = makeIndividual({parent});
    std::shared_ptr<const Individual> grandchild = makeIndividual({child1});

    Util::Lineage lineage;

    std::shared_ptr<const Individual> makeIndividual(const std::vector<std::shared_ptr<const Individual>>& parents) const
    {
        std::vector<uint64_t> parentIDs;
        for(const std::shared_ptr<const Individual>& parent: parents) {
            parentIDs.push_back(parent->getIndividualID());
        }
        const std::shared_ptr<Individual> individual = std::make_shared<Individual>(rep);
        individual->setParentIDs(parentIDs);
        return individual;
    }

    double distance(const std::shared_ptr<const Individual>& first, const std::shared_ptr<const Individual>& second) const
    {
        return lineage.getDistances(first->getIndividualID()).at(second->getIndividualID());
    }
};

TEST_F(LineageTest, aCloneHasNoParent)
{
    EXPECT_EQ(parent->getParentIDs(), (std::vector<uint64_t>{founder->getIndividualID()}));
    EXPECT_TRUE(parent->cloneSharedPtr()->getParentIDs().empty());
    EXPECT_TRUE(parent->cloneUniquePtr()->getParentIDs().empty());
}

TEST_F(LineageTest, distances)
{
    // The order of the individuals does not matter.
    lineage.update({grandchild, child2, child1, parent, stranger, founder});
    EXPECT_EQ(distance(founder, founder), 0);
    EXPECT_EQ(distance(parent, child1), 1);
    EXPECT_EQ(distance(child1, parent), 1);
    EXPECT_EQ(distance(child1, child2), 2);
    EXPECT_EQ(distance(grandchild, child2), 3);
    EXPECT_EQ(distance(grandchild, founder), 3);
    EXPECT_EQ(distance(grandchild, stranger), std::numeric_limits<double>::infinity());
}

TEST_F(LineageTest, distancesWithSeveralParents)
{
    const std::shared_ptr<const Individual> hybrid = makeIndividual({child1, stranger});
    const std::shared_ptr<const Individual> strangerChild = makeIndividual({stranger});
    // The parent is also the grandparent of the inbred: the shortest path is used.
    const std::shared_ptr<const Individual> inbred = makeIndividual({grandchild, parent});

    lineage.update({founder, stranger, parent, child1, child2, grandchild, hybrid, strangerChild, inbred});
    EXPECT_EQ(distance(hybrid, strangerChild), 2);
    EXPECT_EQ(distance(hybrid, child2), 3);
    EXPECT_EQ(distance(inbred, child2), 2);
    EXPECT_EQ(distance(inbred, hybrid), 3);
    // Both are related to the hybrid, but they have no common ancestor.
    EXPECT_EQ(distance(child2, strangerChild), std::numeric_limits<double>::infinity());
}

TEST_F(LineageTest, deadIndividualsAreRemoved)
{
    lineage.update({founder, stranger, parent, child1, child2, grandchild});

    // The ancestors of the grandchild are kept, unlike the stranger and child2.
    lineage.update({grandchild});
    EXPECT_EQ(distance(grandchild, child1), 1);
    EXPECT_EQ(distance(grandchild, founder), 3);
    EXPECT_THROW(distance(grandchild, stranger), std::out_of_range);
    EXPECT_THROW(distance(child2, grandchild), std::out_of_range);
}

TEST_F(LineageTest, ancestorsDeadBeforeTheFirstUpdate)
{
    // The parent is only known by its ID.
    lineage.update({child1, child2});
    EXPECT_EQ(distance(child1, child2), 2);
    EXPECT_THROW(distance(child1, founder), std::out_of_range);
}

TEST_F(LineageTest, closestRelativeGenerator)
{
    auto sharedLineage = std::make_shared<Util::Lineage>();
    sharedLineage->update({stranger, parent, child1, child2, grandchild});
    const Data::DataValue current = Data::DataValue::scalar<std::shared_ptr<const Individual>>(child1);
    RNG::RNG rng;

    // The truncation always selects the highest fitness: the closest individual.
    const auto selector = std::make_shared<Selection::TruncationSelector>();
    const Generators::ClosestRelativeGenerator generator({stranger, child2, grandchild}, sharedLineage, selector);
    EXPECT_EQ(generator.mutate(current, rng).getScalar<std::shared_ptr<const Individual>>(), grandchild);
    EXPECT_EQ(generator.cloneUniquePtr()->mutate(current, rng).getScalar<std::shared_ptr<const Individual>>(), grandchild);

    // Without relative, an individual is still returned.
    const Generators::ClosestRelativeGenerator strangers({stranger}, sharedLineage, selector);
    EXPECT_EQ(strangers.mutate(current, rng).getScalar<std::shared_ptr<const Individual>>(), stranger);

    const Generators::ClosestRelativeGenerator empty({}, sharedLineage, selector);
    EXPECT_THROW(empty.mutate(current, rng), std::out_of_range);
}
