// CIP skill wheel grid configuration: the fixed tile data, the revelation stages and the tile orders.

#include "skillwheel/gridconfiguration.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <stdexcept>
#include <vector>

using tibia::skillwheel::gridConfiguration;

TEST(GridConfiguration, MaxPointsGrowFromTheCentre)
{
    const auto& grid = gridConfiguration();
    EXPECT_EQ(grid.maxPoints(0), 200);
    EXPECT_EQ(grid.maxPoints(1), 150);
    EXPECT_EQ(grid.maxPoints(8), 75);
    EXPECT_EQ(grid.maxPoints(14), 50);
    EXPECT_EQ(grid.maxPoints(21), 50);
    EXPECT_EQ(grid.maxPoints(35), 200);
    int total = 0;
    for (int tile = 0; tile < 36; ++tile)
        total += grid.maxPoints(tile);
    EXPECT_EQ(total, 4000);
}

TEST(GridConfiguration, PerksByTileAndVocation)
{
    const auto& grid = gridConfiguration();
    EXPECT_EQ(grid.smallPerk(0, 0), 2);
    EXPECT_EQ(grid.smallPerk(1, 4), 4);
    EXPECT_EQ(grid.smallPerk(14, 2), 3);
    EXPECT_EQ(grid.mediumPerk(0, 0), 8);
    EXPECT_EQ(grid.mediumPerk(0, 4), 39);
    EXPECT_EQ(grid.mediumPerk(7, 3), 32);
    EXPECT_EQ(grid.mediumPerk(8, 3), 46);
    EXPECT_EQ(grid.mediumPerk(35, 2), 23);
    EXPECT_EQ(grid.largePerk(0, 3), 0);
    EXPECT_EQ(grid.largePerk(1, 3), 11);
    EXPECT_EQ(grid.largePerk(3, 4), 15);
}

/// 15.40: where the leech, mastery and vessel perks sit (the server's wheel has the same slices).
TEST(GridConfiguration, SharedPerkTiles)
{
    const auto& grid = gridConfiguration();
    const auto tilesOf = [&grid](const int perk) {
        std::vector<int> tiles;
        for (int tile = 0; tile < 36; ++tile)
            if (grid.mediumPerk(tile, 0) == perk)
                tiles.push_back(tile + 1);
        return tiles;
    };
    EXPECT_EQ(tilesOf(5), (std::vector<int> { 2, 12, 19, 34 }));
    EXPECT_EQ(tilesOf(6), (std::vector<int> { 3, 18, 25, 35 }));
    EXPECT_EQ(tilesOf(37), (std::vector<int> { 5, 7, 10, 15, 22, 27, 30, 32 }));
    EXPECT_EQ(tilesOf(46), (std::vector<int> { 9, 17, 20, 28 }));
}

TEST(GridConfiguration, OutOfRangeThrows)
{
    const auto& grid = gridConfiguration();
    EXPECT_THROW(grid.maxPoints(36), std::out_of_range);
    EXPECT_THROW(grid.maxPoints(-1), std::out_of_range);
    EXPECT_THROW(grid.smallPerk(0, 5), std::out_of_range);
    EXPECT_THROW(grid.mediumPerk(36, 0), std::out_of_range);
    EXPECT_THROW(grid.mediumPerk(0, -1), std::out_of_range);
    EXPECT_THROW(grid.largePerk(4, 0), std::out_of_range);
}

TEST(GridConfiguration, RevelationStages)
{
    const auto& grid = gridConfiguration();
    EXPECT_EQ(grid.revelationStage(-5), 0);
    EXPECT_EQ(grid.revelationStage(249), 0);
    EXPECT_EQ(grid.revelationStage(250), 1);
    EXPECT_EQ(grid.revelationStage(499), 1);
    EXPECT_EQ(grid.revelationStage(500), 2);
    EXPECT_EQ(grid.revelationStage(999), 2);
    EXPECT_EQ(grid.revelationStage(1000), 3);
    EXPECT_EQ(grid.revelationStage(5000), 3);
}

TEST(GridConfiguration, TileOrders)
{
    const auto& grid = gridConfiguration();
    const std::array<int, 4> centre = { 14, 15, 20, 21 };
    EXPECT_EQ(grid.centreTiles(), centre);
    const auto& order = grid.tilesFromCentre();
    EXPECT_EQ(order[0], 14);
    EXPECT_EQ(order[3], 20);
    EXPECT_EQ(order[4], 13);
    EXPECT_EQ(order[32], 0);
    EXPECT_EQ(order[35], 30);
    auto sorted = order;
    std::sort(sorted.begin(), sorted.end());
    for (int tile = 0; tile < 36; ++tile)
        EXPECT_EQ(sorted[tile], tile);
}
