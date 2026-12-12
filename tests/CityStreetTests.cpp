// Streets, stations and the grid: reaching every building through the
// street network, the route planner's distances and paths, the limit of
// four buildings per intersection the view's placement needs, and the
// free plots of the grid. What stands inside the buildings is in
// CityTests.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/World.hpp"

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}
}  // namespace

TEST(City, EveryBuildingIsReachable) {
    const sim::City city = Generate(3, 300);
    sim::RoutePlanner routes(city);
    const sim::NodeId origin = city.buildings.front().entrance;
    for (const sim::Building& building : city.buildings) {
        EXPECT_TRUE(routes.DistanceMeters(origin, building.entrance))
            << building.name;
    }
    // A few streets were removed, but never so many that nodes are cut off.
    for (const sim::CityNode& node : city.nodes) {
        EXPECT_TRUE(routes.DistanceMeters(sim::NodeId{0}, node.id));
    }
}

TEST(RoutePlanner, FindsShortestGridDistance) {
    sim::City city;
    for (std::uint32_t index = 0; index < 4; ++index) {
        city.nodes.push_back({.id = sim::NodeId{index}, .x = 0, .z = 0});
    }
    // 0 - 1 - 2 is 200 m; the direct 0 - 2 street is 500 m; 3 is isolated.
    city.edges = {{.from = sim::NodeId{0}, .to = sim::NodeId{1},
                   .lengthMeters = 100},
                  {.from = sim::NodeId{1}, .to = sim::NodeId{2},
                   .lengthMeters = 100},
                  {.from = sim::NodeId{0}, .to = sim::NodeId{2},
                   .lengthMeters = 500}};
    sim::RoutePlanner routes(city);
    EXPECT_EQ(routes.DistanceMeters(sim::NodeId{0}, sim::NodeId{2}), 200U);
    EXPECT_EQ(routes.DistanceMeters(sim::NodeId{2}, sim::NodeId{0}), 200U);
    EXPECT_EQ(routes.DistanceMeters(sim::NodeId{1}, sim::NodeId{1}), 0U);
    EXPECT_FALSE(routes.DistanceMeters(sim::NodeId{0}, sim::NodeId{3}));
    EXPECT_FALSE(routes.DistanceMeters(sim::NodeId{0}, sim::NodeId{9}));

    const std::vector<sim::NodeId> expected{sim::NodeId{0}, sim::NodeId{1},
                                            sim::NodeId{2}};
    EXPECT_EQ(routes.Path(sim::NodeId{0}, sim::NodeId{2}), expected);
    EXPECT_EQ(routes.Path(sim::NodeId{1}, sim::NodeId{1}),
              std::vector<sim::NodeId>{sim::NodeId{1}});
    EXPECT_TRUE(routes.Path(sim::NodeId{0}, sim::NodeId{3}).empty());
}

// The view places a building on one of the four corners of its entrance
// node, and pushes a fifth building out to a far ring where it overlaps a
// neighbour. Generation must therefore never put more than four buildings
// at one intersection, depots included.
TEST(City, NoIntersectionHasMoreThanFourBuildings) {
    for (const std::uint64_t seed : {1U, 7U, 33U}) {
        for (const std::uint32_t residents : {100U, 1000U, 4000U, 10000U}) {
            const sim::World world = sim::World::Generate(
                {.seed = seed, .robots = residents});
            std::unordered_map<std::uint64_t, std::uint32_t> at;
            for (const sim::Building& building : world.State().city.buildings) {
                ++at[building.entrance.value];
            }
            for (const auto& [node, count] : at) {
                EXPECT_LE(count, 4U) << "seed=" << seed
                                     << " residents=" << residents
                                     << " node=" << node;
            }
        }
    }
}

// A free plot is a corner of an intersection no building stands on: the
// view draws a park there, and construction raises a building on it, so
// the saved list must hold exactly the corners that are free - a node's
// slots after its buildings - sorted by node and then corner.
TEST(City, LotsAreTheFreeCornersOfTheGrid) {
    for (const std::uint64_t seed : {1U, 7U, 33U}) {
        for (const std::uint32_t residents : {100U, 1000U, 10000U}) {
            const sim::City city = Generate(seed, residents);
            std::vector<std::uint32_t> taken(city.nodes.size(), 0);
            for (const sim::Building& building : city.buildings) {
                ++taken.at(building.entrance.value);
            }
            std::vector<sim::CityLot> expected;
            for (std::size_t node = 0; node < taken.size(); ++node) {
                for (std::uint32_t corner = taken.at(node);
                     corner < sim::kCornersPerNode; ++corner) {
                    expected.push_back({.node = sim::NodeId{static_cast<std::uint32_t>(node)},
                                        .corner = corner});
                }
            }
            EXPECT_EQ(city.lots, expected)
                << "seed=" << seed << " residents=" << residents;
            EXPECT_FALSE(city.lots.empty());
        }
    }
}

// Blocks differ in size (task X, decision 2): every column gap and every
// row gap is drawn from [blockMinMeters, blockMaxMeters], and every street
// edge is as long as the distance between its two nodes.
TEST(City, BlockGapsAreInRangeAndEdgesMatchNodeDistance) {
    const sim::CityParams params;
    sim::Pcg32 random = sim::Pcg32::FromSeed(5);
    sim::EntityIdAllocator ids;
    const sim::City city = sim::GenerateCity(params, random, ids);
    ASSERT_FALSE(city.nodes.empty());
    // The grid is square: find its size from the node count.
    std::uint32_t size = 1;
    while (size * size < city.nodes.size()) {
        ++size;
    }
    ASSERT_EQ(static_cast<std::size_t>(size) * size, city.nodes.size());
    // The columns and rows: the distinct node coordinates, sorted.
    std::vector<std::int32_t> columns;
    std::vector<std::int32_t> rows;
    for (const sim::CityNode& node : city.nodes) {
        columns.push_back(node.x);
        rows.push_back(node.z);
    }
    std::ranges::sort(columns);
    columns.erase(std::unique(columns.begin(), columns.end()), columns.end());
    std::ranges::sort(rows);
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
    ASSERT_EQ(columns.size(), static_cast<std::size_t>(size));
    ASSERT_EQ(rows.size(), static_cast<std::size_t>(size));
    const auto expectGapsInRange = [&](const std::vector<std::int32_t>& line) {
        for (std::size_t index = 1; index < line.size(); ++index) {
            const std::int32_t gap = line[index] - line[index - 1];
            EXPECT_GE(gap, static_cast<std::int32_t>(params.blockMinMeters))
                << "between " << (index - 1) << " and " << index;
            EXPECT_LE(gap, static_cast<std::int32_t>(params.blockMaxMeters))
                << "between " << (index - 1) << " and " << index;
        }
    };
    expectGapsInRange(columns);
    expectGapsInRange(rows);
    for (const sim::CityEdge& edge : city.edges) {
        const sim::CityNode& from = city.nodes[edge.from.value];
        const sim::CityNode& to = city.nodes[edge.to.value];
        const auto distance = std::hypot(static_cast<double>(from.x) - to.x,
                                         static_cast<double>(from.z) - to.z);
        EXPECT_EQ(edge.lengthMeters,
                  static_cast<std::uint32_t>(std::lround(distance)))
            << edge.from.value << " - " << edge.to.value;
    }
}

// Blocks differ in size (task X): a seed 1, 2000 robot city draws at least
// two different column gaps, and every gap is in the range.
TEST(CityStreets, BlocksDifferInSize) {
    const sim::City city = Generate(1, 2000);
    const sim::CityParams params;
    std::vector<std::int32_t> columns;
    for (const sim::CityNode& node : city.nodes) {
        columns.push_back(node.x);
    }
    std::ranges::sort(columns);
    columns.erase(std::unique(columns.begin(), columns.end()), columns.end());
    ASSERT_GE(columns.size(), 3U);  // at least two gaps to differ
    std::vector<std::int32_t> gaps;
    for (std::size_t index = 1; index < columns.size(); ++index) {
        gaps.push_back(columns[index] - columns[index - 1]);
        EXPECT_GE(gaps.back(), static_cast<std::int32_t>(params.blockMinMeters));
        EXPECT_LE(gaps.back(), static_cast<std::int32_t>(params.blockMaxMeters));
    }
    std::vector<std::int32_t> distinct = gaps;
    std::ranges::sort(distinct);
    distinct.erase(std::unique(distinct.begin(), distinct.end()),
                   distinct.end());
    EXPECT_GE(distinct.size(), 2U);
}

TEST(RoutePlanner, PathLengthMatchesDistance) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(4);
    sim::EntityIdAllocator ids;
    const sim::City city = sim::GenerateCity({.residents = 80}, random, ids);
    sim::RoutePlanner routes(city);
    const auto edgeLength = [&](sim::NodeId a, sim::NodeId b) {
        for (const sim::CityEdge& edge : city.edges) {
            if ((edge.from == a && edge.to == b) ||
                (edge.from == b && edge.to == a)) {
                return edge.lengthMeters;
            }
        }
        ADD_FAILURE() << "no street between " << a.value << " and " << b.value;
        return 0U;
    };
    const sim::NodeId origin = city.buildings.front().entrance;
    for (const sim::Building& building : city.buildings) {
        const auto path = routes.Path(origin, building.entrance);
        ASSERT_FALSE(path.empty());
        std::uint32_t length = 0;
        for (std::size_t index = 1; index < path.size(); ++index) {
            length += edgeLength(path[index - 1], path[index]);
        }
        EXPECT_EQ(length, routes.DistanceMeters(origin, building.entrance));
    }
}
