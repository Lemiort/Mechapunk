// The venue workplaces (task S8b): a mall, a mini-market, a precinct, a
// hospital, a warehouse and a factory stand in the lab's style of their own
// type, at the floors and the lot that style's rules give, and their rooms
// are the plan's workspaces.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace sim = mechapunk::sim;

namespace {

bool IsVenueStyle(sim::BuildingStyle style) {
    using enum sim::BuildingStyle;
    return style == Mall || style == MiniMarket || style == PoliceStation || style == Hospital ||
           style == Warehouse || style == Factory;
}

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

}  // namespace

// Over a few seeds every venue style stands at least once; each venue stands
// as a workplace whose rooms are all workspaces, at its style's least lot
// (the style's own most for a style that fits the corner), at the lab's
// floors, and the city's save reads back.
TEST(CityVenues, EveryVenueStyleStandsOnTheLabsLot) {
    std::map<sim::BuildingStyle, std::uint32_t> seen;
    for (const std::uint64_t seed : {1ULL, 7ULL, 33ULL, 90ULL}) {
        const sim::City city = Generate(seed, 3000);
        for (const sim::Building& building : city.buildings) {
            if (!IsVenueStyle(building.style)) {
                continue;
            }
            ++seen[building.style];
            const std::string where = building.name + " (seed " + std::to_string(seed) + ")";
            EXPECT_EQ(building.kind, sim::BuildingKind::Workplace) << where;
            const mechapunk::StyleRules& rules =
                mechapunk::RulesOf(mechapunk::PlanStyleOf(building));
            EXPECT_GE(building.lotWidth, static_cast<std::uint32_t>(rules.minWidth)) << where;
            EXPECT_GE(building.lotDepth, static_cast<std::uint32_t>(rules.minDepth)) << where;
            EXPECT_LE(building.lotWidth, std::max<std::uint32_t>(mechapunk::kLotCornerMeters,
                                                                 rules.minWidth))
                << where;
            EXPECT_LE(building.lotDepth, std::max<std::uint32_t>(mechapunk::kLotCornerMeters,
                                                                 rules.minDepth))
                << where;
            if (rules.minWidth > static_cast<int>(mechapunk::kLotCornerMeters)) {
                EXPECT_EQ(building.lotWidth, static_cast<std::uint32_t>(rules.minWidth)) << where;
            }
            if (rules.minDepth > static_cast<int>(mechapunk::kLotCornerMeters)) {
                EXPECT_EQ(building.lotDepth, static_cast<std::uint32_t>(rules.minDepth)) << where;
            }
            EXPECT_GE(building.floors, static_cast<std::uint32_t>(rules.minFloors)) << where;
            EXPECT_LE(building.floors, static_cast<std::uint32_t>(rules.maxFloors)) << where;
            for (const sim::Room& room : building.rooms) {
                EXPECT_EQ(room.kind, sim::RoomKind::Workspace) << where;
            }
        }
    }
    for (const sim::BuildingStyle style :
         {sim::BuildingStyle::Mall, sim::BuildingStyle::MiniMarket,
          sim::BuildingStyle::PoliceStation, sim::BuildingStyle::Hospital,
          sim::BuildingStyle::Warehouse, sim::BuildingStyle::Factory}) {
        EXPECT_GT(seen[style], 0U) << sim::StyleName(style) << " never stands";
    }
}

// A world of venues saves and reads back, which runs the validation of the
// big lots.
TEST(CityVenues, ACityWithVenuesRoundTrips) {
    sim::World world = sim::World::Generate({.seed = 7, .robots = 3000});
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value());
    const auto state = sim::DeserializeWorld(*json);
    ASSERT_TRUE(state.has_value()) << state.error();
    std::uint32_t venues = 0;
    for (const sim::Building& building : state->city.buildings) {
        venues += IsVenueStyle(building.style) ? 1U : 0U;
    }
    EXPECT_GT(venues, 0U);
}
