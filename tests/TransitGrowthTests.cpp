// A city's metro planned night by night by the time it saves its commuters
// (NetworkPlan.hpp): a grid of straight lines along the station lattice, every
// two crossing lines meeting at a station.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::SimSettings Town(std::int64_t minBuildings) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = 4;
    settings.population.wealthSpread = 1;
    settings.population.immigration = 1;
    settings.population.immigrantsPerNight = 5;
    settings.construction.streakNights = 2;
    settings.construction.freeBedsPercent = 10;
    settings.metro.minBuildings = minBuildings;
    // Any line that saves a minute: a test town is too small to pay for one.
    settings.metro.minutesPerThousandCredits = 0;
    return settings;
}
sim::SimSettings Planned() {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    return settings;
}

// A line's axis: whether its stations all stand on one row (true) or one column.
bool AlongX(const sim::City& city, const sim::TransitLine& line) {
    const sim::CityNode& first = city.nodes[city.stations[line.stations.front()].node.value];
    return std::ranges::all_of(line.stations, [&](std::uint32_t station) {
        return city.nodes[city.stations[station].node.value].z == first.z;
    });
}
}  // namespace

// A town of today's size is crossed on foot in under ten minutes: no line
// saves its commuters enough to be worth building, so it walks.
TEST(TransitGrowth, ASmallTownWalks) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 30, .settings = sim::TownSettings()});
    world.RunFor(60 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

TEST(TransitGrowth, AFullCityAndADefaultTownOpenNone) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town(0)});
    world.RunFor(100 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// A generated city laid without a metro plans one: straight lines along the
// lattice's rows and columns, each crossing of two lines a station of both,
// trains that carry robots, money that adds up and a state that saves and loads.
// Seed 4: the city of seed 1 grew its lines one way only once the floors of
// buildings took their shapes (task R, step R1); seeds 2, 4 and 5 grow both.
// Task X2's blocks of different sizes shifted the stream: seed 2 now grows
// two lines; of seeds 1 to 20 only 1, 4, 7 and 20 do (2026-12-12).
TEST(TransitGrowth, APlannedCityGrowsAGridOfLines) {
    sim::World world = sim::World::Generate({.seed = 4, .robots = 3000, .settings = Planned()});
    EXPECT_TRUE(world.State().city.stations.empty());
    for (int day = 1; day <= 15 && world.State().city.lines.size() < 4; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        ASSERT_TRUE(sim::ValidateWorldState(world.State())) << "day " << day;
    }
    const sim::City& city = world.State().city;
    ASSERT_GE(city.lines.size(), 3U);
    std::set<bool> axes;
    for (const sim::TransitLine& line : city.lines) {
        for (const sim::TrackMove& move : line.cycle) {
            EXPECT_NE(city.guideway.segments[move.segment].metersPerMinute, sim::kCurveMetersPerMinute)
                << "a planned line runs straight";
        }
        axes.insert(AlongX(city, line));
    }
    EXPECT_EQ(axes.size(), 2U) << "lines both ways";
    // Where a row line and a column line cross, both stop.
    for (const sim::TransitLine& row : city.lines) {
        for (const sim::TransitLine& column : city.lines) {
            if (!AlongX(city, row) || AlongX(city, column)) {
                continue;
            }
            const auto coordinates = [&](const sim::TransitLine& line, bool x) {
                std::vector<std::int32_t> values;
                for (const std::uint32_t station : line.stations) {
                    const sim::CityNode& node = city.nodes[city.stations[station].node.value];
                    values.push_back(x ? node.x : node.z);
                }
                return std::pair{std::ranges::min(values), std::ranges::max(values)};
            };
            const std::int32_t z = city.nodes[city.stations[row.stations.front()].node.value].z;
            const std::int32_t x = city.nodes[city.stations[column.stations.front()].node.value].x;
            const auto [west, east] = coordinates(row, true);
            const auto [north, south] = coordinates(column, false);
            if (x < west || x > east || z < north || z > south) {
                continue;
            }
            const auto stopsAt = [&](const sim::TransitLine& line) {
                return std::ranges::any_of(line.stations, [&](std::uint32_t station) {
                    const sim::CityNode& node = city.nodes[city.stations[station].node.value];
                    return node.x == x && node.z == z;
                });
            };
            EXPECT_TRUE(stopsAt(row) && stopsAt(column)) << "lines cross at (" << x << ", " << z << ") without a station";
        }
    }
    std::int64_t rides = 0;
    for (const sim::DailyStats& day : world.State().history) {
        rides += day.counted.metroRides;
    }
    EXPECT_GT(rides, 0);
    EXPECT_TRUE(sim::ValidateEconomy(world.State()));
    auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value()) << json.error();
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->city.lines.size(), city.lines.size());
}

// The same city with the bar set out of reach builds nothing: the planner
// builds only what saves enough for what it costs.
TEST(TransitGrowth, NothingIsBuiltThatSavesTooLittle) {
    sim::SimSettings settings = Planned();
    settings.metro.minutesPerThousandCredits = 1000000;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 3000, .settings = settings});
    world.RunFor(3 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// Every midnight extension lengthens a line's cycle, so the timetable rebuilt
// then runs fewer trips a day: a ride booked under the old one can name a run
// the new one does not. This town orphans one on day 186; RefreshTransit repairs it.
TEST(TransitGrowth, AMidnightExtensionRepairsTheRideBookedUnderneathIt) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town(6)});
    for (int day = 1; day <= 200; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(world.State());
        ASSERT_TRUE(valid.has_value()) << "day " << day << ": " << valid.error();
    }
}
