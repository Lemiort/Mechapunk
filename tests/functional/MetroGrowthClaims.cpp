// Claims about a planned metro growing in generated cities (moved here
// 2026-12-13 from TransitGrowth.APlannedCityGrowsAGridOfLines, which ran the
// one seed of 16 that grew three lines in time).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Functional.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr std::uint64_t kSeeds = 20;
constexpr int kDays = 15;

// A line's axis: whether its stations all stand on one row (true) or one column.
bool AlongX(const sim::City& city, const sim::TransitLine& line) {
    const sim::CityNode& first = city.nodes[city.stations[line.stations.front()].node.value];
    return std::ranges::all_of(line.stations, [&](std::uint32_t station) {
        return city.nodes[city.stations[station].node.value].z == first.z;
    });
}

std::pair<std::int32_t, std::int32_t> Span(const sim::City& city, const sim::TransitLine& line, bool x) {
    std::vector<std::int32_t> values;
    for (const std::uint32_t station : line.stations) {
        const sim::CityNode& node = city.nodes[city.stations[station].node.value];
        values.push_back(x ? node.x : node.z);
    }
    return {std::ranges::min(values), std::ranges::max(values)};
}

// What a planned city of 3000 robots built in kDays (it stops at four lines).
struct Grown {
    std::optional<sim::World> world;
    std::string invalid;  // The first day's validation error, if any.
};

Grown Grow(std::uint64_t seed) {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    Grown grown{.world = sim::World::Generate({.seed = seed, .robots = 3000, .settings = settings})};
    for (int day = 1; day <= kDays && grown.world->State().city.lines.size() < 4; ++day) {
        grown.world->RunFor(sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(grown.world->State());
        if (!valid.has_value()) {
            grown.invalid = "day " + std::to_string(day) + ": " + valid.error();
            break;
        }
    }
    return grown;
}

// The lines are a grid: straight, both ways once there are two, every
// crossing of a row line and a column line a station of both; robots ride
// them, the money adds up and the city saves and loads.
functional::Problems GridProblems(const Grown& grown) {
    functional::Problems problems;
    problems.Check(grown.invalid.empty(), grown.invalid);
    const sim::World& world = *grown.world;
    const sim::City& city = world.State().city;
    if (city.lines.empty()) {
        return problems;
    }
    std::set<bool> axes;
    for (const sim::TransitLine& line : city.lines) {
        problems.Check(std::ranges::none_of(line.cycle, [&](const sim::TrackMove& move) {
                           return city.guideway.segments[move.segment].metersPerMinute == sim::kCurveMetersPerMinute;
                       }),
                       "a line curves");
        axes.insert(AlongX(city, line));
    }
    problems.Check(city.lines.size() < 2 || axes.size() == 2, "all lines run one way");
    for (const sim::TransitLine& row : city.lines) {
        for (const sim::TransitLine& column : city.lines) {
            if (!AlongX(city, row) || AlongX(city, column)) {
                continue;
            }
            const std::int32_t z = city.nodes[city.stations[row.stations.front()].node.value].z;
            const std::int32_t x = city.nodes[city.stations[column.stations.front()].node.value].x;
            const auto [west, east] = Span(city, row, true);
            const auto [north, south] = Span(city, column, false);
            if (x < west || x > east || z < north || z > south) {
                continue;
            }
            const auto stopsAt = [&](const sim::TransitLine& line) {
                return std::ranges::any_of(line.stations, [&](std::uint32_t station) {
                    const sim::CityNode& node = city.nodes[city.stations[station].node.value];
                    return node.x == x && node.z == z;
                });
            };
            problems.Check(stopsAt(row) && stopsAt(column),
                           "lines cross at (" + std::to_string(x) + ", " + std::to_string(z) + ") without a station");
        }
    }
    std::int64_t rides = 0;
    for (const sim::DailyStats& day : world.State().history) {
        rides += day.counted.metroRides;
    }
    problems.Check(rides > 0, "nobody rode");
    problems.Check(sim::ValidateEconomy(world.State()).has_value(), "money does not add up");
    const auto json = sim::SerializeWorld(world.State());
    bool saves = json.has_value();
    if (saves) {
        const auto loaded = sim::DeserializeWorld(*json);
        saves = loaded.has_value() && loaded->city.lines.size() == city.lines.size();
    }
    problems.Check(saves, "does not save and load");
    return problems;
}

}  // namespace

// A generated city laid without a metro plans one night by night, as it saves
// its commuters time (NetworkPlan.hpp): within kDays it has three lines, and
// whatever lines it has form a grid.
// REQ-194
TEST(MetroGrowth, APlannedCityGrowsAGridOfLines) {
    std::vector<Grown> grown(kSeeds);
    functional::ExpectHoldsOn("a planned city grows three lines in 15 days", kSeeds, kSeeds,
                              [&](std::uint64_t seed) {
                                  grown[seed - 1] = Grow(seed);
                                  functional::Problems problems;
                                  const auto lines = grown[seed - 1].world->State().city.lines.size();
                                  problems.Check(lines >= 3, std::to_string(lines) + " lines");
                                  return problems;
                              });
    functional::ExpectHoldsOn("its lines form a grid", kSeeds, kSeeds,
                              [&](std::uint64_t seed) { return GridProblems(grown[seed - 1]); });
}
