// Claims about the civic centre of whole cities, on seeds 1 to 20.
// REQ-302

#include <gtest/gtest.h>

#include <cstdint>
#include <iterator>
#include <set>
#include <string>

#include "Functional.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/World.hpp"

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

}  // namespace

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
