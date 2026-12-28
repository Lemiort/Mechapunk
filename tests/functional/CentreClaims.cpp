// Claims about the civic centre of whole cities, on seeds 1 to 20.
// REQ-302

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "Functional.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr std::uint64_t kSeeds = 20;

// The square is a whole block with as many streets on one side as on the other
// (one more on the far side of a grid that has no middle block), and no
// building stands on the land kept for the centre.
void CheckCentre(const sim::City& city, functional::Problems& problems) {
    problems.Check(city.centre.has_value(), "no centre");
    if (!city.centre) {
        return;
    }
    const auto valid = sim::ValidateCentre(city);
    problems.Check(valid.has_value(), valid ? "" : valid.error());
    for (const bool columns : {true, false}) {
        std::set<std::int32_t> lines;
        for (const sim::CityNode& node : city.nodes) {
            lines.insert(columns ? node.x : node.z);
        }
        const sim::CityNode& low = city.nodes[city.centre->corners[0].value];
        const sim::CityNode& high = city.nodes[city.centre->corners[3].value];
        const auto before = std::distance(lines.begin(), lines.find(columns ? low.x : low.z));
        const auto after = std::distance(lines.find(columns ? high.x : high.z), lines.end()) - 1;
        problems.Check(before == after || before + 1 == after,
                       std::to_string(before) + " streets before the square, " + std::to_string(after) +
                           " after it");
    }
    for (const sim::Building& building : city.buildings) {
        const sim::LandRect lot =
            sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
        for (const sim::LandRect& kept : sim::CentreLand(city)) {
            problems.Check(!sim::Overlaps(lot, kept), building.name + " stands on the centre's land");
        }
    }
}

// How far along the way from `from` to `to` it enters and leaves the lot, both
// from 0 to 1; nothing when it passes beside it.
std::optional<std::pair<double, double>> Crossing(const sim::LandRect& lot, std::array<double, 2> from,
                                                  std::array<double, 2> to) {
    double enter = 0.0;
    double leave = 1.0;
    const std::array<std::array<double, 2>, 2> sides{{{static_cast<double>(lot.x0), static_cast<double>(lot.x1)},
                                                      {static_cast<double>(lot.z0), static_cast<double>(lot.z1)}}};
    for (std::size_t axis = 0; axis < 2; ++axis) {
        const double way = to[axis] - from[axis];
        if (way == 0.0) {
            if (from[axis] < sides[axis][0] || from[axis] > sides[axis][1]) {
                return std::nullopt;
            }
            continue;
        }
        const double one = (sides[axis][0] - from[axis]) / way;
        const double two = (sides[axis][1] - from[axis]) / way;
        enter = std::max(enter, std::min(one, two));
        leave = std::min(leave, std::max(one, two));
    }
    return enter < leave ? std::optional{std::pair{enter, leave}} : std::nullopt;
}

}  // namespace

// From a hundred meters over every crossing on the edge of a full-size city no
// home hides any of the clock. An office tower may: those are printed.
// SC-006 REQ-306
TEST(CentreClaims, NoHomeHidesTheClock) {
    functional::ExpectHoldsOn("the clock over the homes", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 10000});
        const sim::City& city = world.State().city;
        const double floorHeight = static_cast<double>(mechapunk::KitParams{}.floorHeight);
        const sim::Building& hall = *city.FindBuilding(city.centre->cityHall);
        const sim::LandRect lot = sim::LotRect(city, hall.frontage, hall.lotWidth, hall.lotDepth);
        const std::array<double, 2> tower{(lot.x0 + lot.x1) * 0.5, (lot.z0 + lot.z1) * 0.5};
        constexpr double kEye = 100.0;
        constexpr double kClockFoot = mechapunk::kClockHeightMeters - mechapunk::kClockRadiusMeters;
        for (const sim::Building& building : city.buildings) {
            problems.Check(building.kind != sim::BuildingKind::Habitat || building.floors < hall.floors,
                           building.name + " is as high as the tower");
        }
        const auto [west, east] = std::ranges::minmax(city.nodes, {}, &sim::CityNode::x);
        const auto [north, south] = std::ranges::minmax(city.nodes, {}, &sim::CityNode::z);
        std::size_t views = 0;
        std::set<std::string> offices;
        std::size_t hidden = 0;
        for (const sim::CityNode& node : city.nodes) {
            if (node.x != west.x && node.x != east.x && node.z != north.z && node.z != south.z) {
                continue;
            }
            ++views;
            bool office = false;
            const std::array<double, 2> eye{static_cast<double>(node.x), static_cast<double>(node.z)};
            for (const sim::Building& building : city.buildings) {
                if (building.id == hall.id) {
                    continue;
                }
                const auto crossing = Crossing(
                    sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth), eye, tower);
                // The line of sight is lowest at one end of the lot or the other.
                const auto height = [&](double way) { return kEye + ((kClockFoot - kEye) * way); };
                if (!crossing || building.floors * floorHeight <=
                                     std::min(height(crossing->first), height(crossing->second))) {
                    continue;
                }
                if (building.kind == sim::BuildingKind::Habitat) {
                    problems.Check(false, building.name + " hides the clock");
                } else {
                    office = true;
                    offices.insert(building.name);
                }
            }
            hidden += office ? 1 : 0;
        }
        problems.Check(views > 0, "no crossing on the edge");
        if (hidden > 0) {
            std::string names;
            for (const std::string& name : offices) {
                names += (names.empty() ? "" : ", ") + name;
            }
            std::printf("  seed %llu: workplaces hide the clock from %zu of %zu crossings: %s\n",
                        static_cast<unsigned long long>(seed), hidden, views, names.c_str());
        }
        return problems;
    });
}

// SC-001
TEST(CentreClaims, EveryCityHasItsSquareInTheMiddle) {
    functional::ExpectHoldsOn("a square in the middle", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        CheckCentre(sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()})
                        .State()
                        .city,
                    problems);
        CheckCentre(sim::World::Generate({.seed = seed, .robots = 3000}).State().city, problems);
        return problems;
    });
}

// SC-002
TEST(CentreClaims, ATownOfAThousandDaysKeepsItsCentre) {
    functional::ExpectHoldsOn("the centre after 1000 days", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        sim::World world =
            sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()});
        world.RunFor(1000 * sim::kMinutesPerDay);
        CheckCentre(world.State().city, problems);
        const auto valid = sim::ValidateWorldState(world.State());
        problems.Check(valid.has_value(), valid ? "" : valid.error());
        return problems;
    });
}
