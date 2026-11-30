// Where new track runs over the streets (task N, step N7a): no U-turns, turns
// only away from stations, junctions with the track of its own level but no
// flat crossings, and track of the other level no obstacle.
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
    const auto path = sim::PlanTrackPath(city, At(40, 0), At(0, 0), At(80, 80), 0);
    ASSERT_EQ(path.size(), 4U);
    EXPECT_EQ(path[1], At(80, 0)) << "it leaves the end straight on, away from the line";
    EXPECT_EQ(Turns(city, path), 1U);
    EXPECT_EQ(path.back(), At(80, 80));
}

TEST(TrackPaths, NoFlatCrossingOfItsOwnLevel) {
    // A row line along z = 40 ends at x = 40; a column line at x = 80 runs
    // from z = 0 to z = 120 on level 1, as laid.
    sim::City city = GridCity({{0, 40}, {40, 40}, {80, 0}, {80, 120}});
    // At level 1 nothing stands in the way of the row's level-0 track: it
    // runs straight on over the column line.
    const auto above = sim::PlanTrackPath(city, At(40, 40), At(0, 40), At(120, 40), 0);
    ASSERT_FALSE(above.empty());
    EXPECT_TRUE(RunsStraightThrough(above, At(40, 40), At(80, 40), At(120, 40)));
    // Lay the column line on level 0 instead: now the row may not cross it
    // straight, and goes round by the column's own blocks, a junction.
    for (sim::TrackPoint& point : city.guideway.nodes) {
        if (point.y == sim::kLevelDeckMm[1]) {
            point.y = sim::kLevelDeckMm[0];
        }
    }
    const auto round = sim::PlanTrackPath(city, At(40, 40), At(0, 40), At(120, 40), 0);
    ASSERT_FALSE(round.empty());
    EXPECT_FALSE(RunsStraightThrough(round, At(40, 40), At(80, 40), At(120, 40)));
    EXPECT_EQ(round.back(), At(120, 40));
    Turns(city, round);
    // The column's own level-1 run would cross it the same way at level 1.
    const auto columnLevel = sim::PlanTrackPath(city, At(40, 40), At(0, 40), At(120, 40), 1);
    ASSERT_FALSE(columnLevel.empty());
    EXPECT_TRUE(RunsStraightThrough(columnLevel, At(40, 40), At(80, 40), At(120, 40)));
}

TEST(TrackPaths, NeverTurnsAtAStation) {
    // From the row's end the only way south is through a turn; the end
    // station itself is no place to turn, so the path runs on a block first.
    const sim::City city = GridCity({{0, 0}, {40, 0}, {80, 40}});
    const auto path = sim::PlanTrackPath(city, At(40, 0), At(0, 0), At(40, 80), 0);
    ASSERT_FALSE(path.empty());
    EXPECT_EQ(path[1], At(80, 0));
    Turns(city, path);
    // A new line may start any way, but still never turns at a station.
    const auto fresh = sim::PlanTrackPath(city, At(80, 40), sim::NodeId{999}, At(0, 120), 0);
    ASSERT_FALSE(fresh.empty());
    Turns(city, fresh);
}
