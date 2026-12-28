// The style a building is dressed in: that it is read off the building's own
// id, kind and floor count, so no draw of the city's stream moves it, and
// that a city wears more than one kind of block. What a generated city puts
// inside its buildings is in CityTests.cpp, the streets, the route planner
// and the free plots are in CityStreetTests.cpp.

#include <set>
#include <string_view>
#include <iterator>
#include <gtest/gtest.h>

#include <cstdint>
#include <map>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"

namespace sim = mechapunk::sim;

namespace {
// How many buildings of each style one kind of building has.
using StyleCounts = std::map<sim::BuildingStyle, std::uint32_t>;

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}
}  // namespace

// A building's style is settled the moment the building is: it equals
// `StyleOf` of its own data, so a save round trip and a rerun of the seed
// both give it again. And a city of 1000 robots wears more than one style
// of each kind.
//
// The no-style-fills-half rule stands for habitats only (restated
// 2026-12-09, task S5c): a workplace's floors are the least height whose
// plan holds its jobs, and those workplaces stand one to three floors
// tall, where `StyleOf` dresses low workplaces as sawtooth sheds - seed 1
// gave 14 sheds among 25 workplaces and seed 33 13 among 24, while every
// seed still wears four or five styles. Habitats keep the full rule: no
// style fills half of them on any of the three seeds.
// REQ-036 REQ-093
TEST(City, StyleIsSettledAndSpreads) {
    for (const std::uint64_t seed : {1ULL, 7ULL, 33ULL}) {
        const sim::City city = Generate(seed, 1000);
        std::map<sim::BuildingKind, StyleCounts> counts;
        for (const sim::Building& building : city.buildings) {
            if (building.kind == sim::BuildingKind::Civic) {
                continue;  // One of its kind, in a style of its own (REQ-304).
            }
            // The seed dormitory carries `BuildingStyle::Dorm`, which
            // `StyleOf` never gives (task S5a); S6's rooms make the switch
            // complete, so every other building still equals `StyleOf`.
            // A venue workplace carries its type's style (task S8b).
            const bool venue = building.style >= sim::BuildingStyle::Mall &&
                               building.style < sim::BuildingStyle::Dorm;
            if (building.style != sim::BuildingStyle::Dorm && !venue) {
                EXPECT_EQ(building.style,
                          sim::StyleOf(building.kind, building.id,
                                       building.floors))
                    << seed << ' ' << building.name;
            }
            ++counts[building.kind][building.style];
        }
        for (const auto& [kind, byStyle] : counts) {
            std::uint32_t total = 0;
            for (const auto& [style, count] : byStyle) {
                total += count;
            }
            EXPECT_GT(byStyle.size(), 1U)
                << seed << " every building of kind "
                << (kind == sim::BuildingKind::Habitat ? "a habitat"
                                                       : "a workplace")
                << " has the same style";
            if (kind != sim::BuildingKind::Habitat) {
                continue;  // Workplaces: the sheds fill half by design.
            }
            for (const auto& [style, count] : byStyle) {
                EXPECT_LE(count * 2U, total)
                    << seed << " style "
                    << static_cast<std::uint8_t>(style) << " of kind "
                    << static_cast<std::uint8_t>(kind) << " in " << total
                    << " buildings";
            }
        }
    }
}

// REQ-042
TEST(City, EveryStyleHasItsOwnName) {
    constexpr sim::BuildingStyle kAll[] = {
        sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,
        sim::BuildingStyle::Terraced,   sim::BuildingStyle::Gallery,
        sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper,
        sim::BuildingStyle::TwinTowers, sim::BuildingStyle::Shed,
        sim::BuildingStyle::Dorm};
    std::set<std::string_view> names;
    for (const sim::BuildingStyle style : kAll) {
        EXPECT_FALSE(sim::StyleName(style).empty());
        names.insert(sim::StyleName(style));
    }
    EXPECT_EQ(names.size(), std::size(kAll));
}

// Tall buildings get towers, low workshops sheds (task R's height rules,
// moved here from `BuildingFormTests` with S5c; the skyscraper's machine
// floors went to `PlatesTests` with the plates, retired with them in S6f).
// REQ-036
TEST(City, StylesFollowTheHeight) {
    std::map<sim::BuildingStyle, int> tall;
    for (std::uint64_t id = 1; id < 200; ++id) {
        ++tall[sim::StyleOf(sim::BuildingKind::Habitat, sim::EntityId{id}, 30)];
        const sim::BuildingStyle low =
            sim::StyleOf(sim::BuildingKind::Workplace, sim::EntityId{id}, 2);
        EXPECT_NE(low, sim::BuildingStyle::Skyscraper);
        EXPECT_NE(sim::StyleOf(sim::BuildingKind::Workplace, sim::EntityId{id}, 9),
                  sim::BuildingStyle::Shed);
        EXPECT_NE(sim::StyleOf(sim::BuildingKind::Habitat, sim::EntityId{id}, 9),
                  sim::BuildingStyle::Shed);
    }
    EXPECT_GT(tall[sim::BuildingStyle::Skyscraper], 40);
    EXPECT_GT(tall.size(), 5U);
}
