// Where new track runs over the streets (task N, step N7a): no U-turns, turns
// only away from stations, crossing track no obstacle (it runs on the other
// level), and track along a block kept off when it may not be shared.
#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace sim = mechapunk::sim;

namespace {

// A 4 by 4 street grid of 40 m blocks with stations at the given corners,
// and its grid track laid (rows at level 0, columns at level 1).
sim::City GridCity(const std::vector<std::array<std::int32_t, 2>>& places) {
    sim::City city;
    for (std::int32_t z = 0; z < 4; ++z) {
        for (std::int32_t x = 0; x < 4; ++x) {
            city.nodes.push_back({sim::NodeId{static_cast<std::uint32_t>(city.nodes.size())}, x * 40, z * 40});
        }
    }
    for (std::int32_t z = 0; z < 4; ++z) {
        for (std::int32_t x = 0; x + 1 < 4; ++x) {
            city.edges.push_back({sim::NodeId{static_cast<std::uint32_t>((z * 4) + x)},
                                  sim::NodeId{static_cast<std::uint32_t>((z * 4) + x + 1)}, 40});
        }
    }
    for (std::int32_t x = 0; x < 4; ++x) {
        for (std::int32_t z = 0; z + 1 < 4; ++z) {
            city.edges.push_back({sim::NodeId{static_cast<std::uint32_t>((z * 4) + x)},
                                  sim::NodeId{static_cast<std::uint32_t>(((z + 1) * 4) + x)}, 40});
        }
    }
    for (const auto& place : places) {
        city.stations.push_back({sim::NodeId{static_cast<std::uint32_t>((place[1] / 40 * 4) + (place[0] / 40))}, "S"});
    }
    sim::LaidNetwork laid = sim::LayGridTracks(city);
    city.guideway = std::move(laid.guideway);
    city.lines = std::move(laid.lines);
    return city;
}

sim::NodeId At(std::int32_t x, std::int32_t z) {
    return sim::NodeId{static_cast<std::uint32_t>((z / 40 * 4) + (x / 40))};
}

// How many times a path changes direction, and whether it turns at a station.
std::uint32_t Turns(const sim::City& city, const std::vector<sim::NodeId>& path) {
    std::uint32_t turns = 0;
    for (std::size_t index = 1; index + 1 < path.size(); ++index) {
        const sim::CityNode& a = city.nodes[path[index - 1].value];
        const sim::CityNode& b = city.nodes[path[index].value];
        const sim::CityNode& c = city.nodes[path[index + 1].value];
        if ((b.x - a.x) * (c.z - b.z) != (b.z - a.z) * (c.x - b.x)) {
            ++turns;
            for (const sim::Station& station : city.stations) {
                EXPECT_NE(station.node, path[index]) << "a turn at a station";
            }
        }
    }
    return turns;
}

// Whether a path runs straight through a node: in from one side, out the other.
bool RunsStraightThrough(const std::vector<sim::NodeId>& path, sim::NodeId a, sim::NodeId node, sim::NodeId b) {
    for (std::size_t index = 1; index + 1 < path.size(); ++index) {
        if (path[index] == node && ((path[index - 1] == a && path[index + 1] == b) ||
                                    (path[index - 1] == b && path[index + 1] == a))) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(TrackPaths, ALineEndTurnsOnceAwayFromItsStations) {
    // A row line along z = 0 from x = 0 to x = 40; on from its east end to the
    // corner two blocks south of x = 80.
    const sim::City city = GridCity({{0, 0}, {40, 0}});
    const auto path = sim::PlanTrackPath(city, At(40, 0), At(0, 0), At(80, 80));
    ASSERT_EQ(path.size(), 4U);
    EXPECT_EQ(path[1], At(80, 0)) << "it leaves the end straight on, away from the line";
    EXPECT_EQ(Turns(city, path), 1U);
    EXPECT_EQ(path.back(), At(80, 80));
}

TEST(TrackPaths, CrossingTrackIsNoObstacle) {
    // A row line along z = 40 ends at x = 40; a column line at x = 80 runs
    // from z = 0 to z = 120. East-west track stands on level 0 and north-south
    // track on level 1, so the row runs straight on over the column.
    const sim::City city = GridCity({{0, 40}, {40, 40}, {80, 0}, {80, 120}});
    const auto path = sim::PlanTrackPath(city, At(40, 40), At(0, 40), At(120, 40));
    ASSERT_FALSE(path.empty());
    EXPECT_TRUE(RunsStraightThrough(path, At(40, 40), At(80, 40), At(120, 40)));
}

TEST(TrackPaths, WithoutSharingItKeepsOffTrackAlongABlock) {
    // The column line at x = 80 runs along the blocks of that street. A path
    // that may not share track goes round them; one that may, runs along them.
    const sim::City city = GridCity({{0, 40}, {40, 40}, {80, 0}, {80, 120}});
    const auto along = [&](const std::vector<sim::NodeId>& path) {
        for (std::size_t index = 1; index < path.size(); ++index) {
            const sim::CityNode& a = city.nodes[path[index - 1].value];
            const sim::CityNode& b = city.nodes[path[index].value];
            if (a.x == 80 && b.x == 80) {
                return true;
            }
        }
        return false;
    };
    const auto shared = sim::PlanTrackPath(city, At(40, 40), At(0, 40), At(80, 80), true);
    ASSERT_FALSE(shared.empty());
    EXPECT_TRUE(along(shared));
    // The row line's own tail east of x = 40 is taken up when it is laid on.
    const auto apart = sim::PlanTrackPath(city, At(40, 40), At(0, 40), At(120, 80), false,
                                          sim::TailSegments(city, 0, true));
    ASSERT_FALSE(apart.empty());
    EXPECT_FALSE(along(apart));
    Turns(city, apart);
}

TEST(TrackPaths, NeverTurnsAtAStation) {
    // From the row's end the only way south is through a turn; the end
    // station itself is no place to turn, so the path runs on a block first.
    const sim::City city = GridCity({{0, 0}, {40, 0}, {80, 40}});
    const auto path = sim::PlanTrackPath(city, At(40, 0), At(0, 0), At(40, 80));
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path[1], At(80, 0));
    Turns(city, path);
    // A new line may start any way, but still never turns at a station.
    const auto fresh = sim::PlanTrackPath(city, At(80, 40), sim::NodeId{999}, At(0, 120));
    ASSERT_FALSE(fresh.empty());
    Turns(city, fresh);
}

// A tail needs its blocks free: 53.5 m on past the station, the next block
// and part of the one after.
TEST(TrackPaths, ATailNeedsItsBlocksFree) {
    const sim::City city = GridCity({{0, 40}, {40, 40}, {80, 0}, {80, 120}});
    // West of x = 80 along z = 80 nothing runs; south along x = 80 the column does.
    EXPECT_TRUE(sim::TailFits(city, At(40, 80), At(80, 80)));
    EXPECT_FALSE(sim::TailFits(city, At(80, 40), At(80, 0)));
    // The row's own tail east of its end is free once it is taken up.
    EXPECT_FALSE(sim::TailFits(city, At(40, 40), At(0, 40)));
    EXPECT_TRUE(sim::TailFits(city, At(40, 40), At(0, 40), sim::TailSegments(city, 0, true)));
}
