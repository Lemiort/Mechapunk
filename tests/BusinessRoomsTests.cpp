// REQ-333: every business has a room of its own, and nobody else's way leads
// through it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "FloorRooms.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "ShelfGoods.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

using namespace mechapunk;

namespace {

std::int64_t Shops(const LabFloorPlan& plan) {
    return std::ranges::count_if(plan.units, [](const LabUnit& unit) { return IsShop(unit.kind); });
}

bool Apart(const LabRect& a, const LabRect& b) {
    constexpr float kTouch = 0.02F;
    return a.x1 <= b.x0 + kTouch || b.x1 <= a.x0 + kTouch || a.z1 <= b.z0 + kTouch || b.z1 <= a.z0 + kTouch;
}

// Every business of the building stands in a unit, and no way from another
// room to the street has a point in it.
void ExpectOwnRooms(const sim::Building& building) {
    const InteriorReplan replan = ReplanInterior(building, {});
    std::vector<std::pair<RoomPlan, std::uint32_t>> rooms;
    for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
        for (RoomPlan& plan : RoomsOfFloor(building, replan, floor)) {
            rooms.emplace_back(std::move(plan), floor);
        }
    }
    for (const auto& [plan, floor] : rooms) {
        const auto room = std::ranges::find(building.rooms, plan.room, &sim::Room::id);
        ASSERT_NE(room, building.rooms.end());
        if (room->kind == sim::RoomKind::Apartment) {
            continue;
        }
        EXPECT_TRUE(plan.unit.has_value()) << building.name << ": " << room->name;
        const bool offices = plan.unit && IsWorkspaceZone(FloorPlanOf(replan, floor)->units.at(*plan.unit).kind);
        if (offices || room->kind == sim::RoomKind::CrewRoom) {
            continue;  // Offices have passages between their rooms (REQ-317).
        }
        for (const auto& [other, from] : rooms) {
            if (other.room == plan.room) {
                continue;
            }
            for (const NavPoint& at : WayOutOf(replan, from, other, 0)) {
                constexpr float kInside = 0.2F;
                EXPECT_FALSE(!at.outside && at.floor == floor && at.position.x > plan.minimum.x + kInside &&
                             at.position.x < plan.maximum.x - kInside && at.position.z > plan.minimum.z + kInside &&
                             at.position.z < plan.maximum.z - kInside)
                    << building.name << ": a way crosses " << room->name;
            }
        }
    }
}

}  // namespace

TEST(BusinessRooms, ADormitoryDividesAShopForAThirdBusiness) {
    KitParams params;
    params.style = LabStyle::Dorm;
    params.lotWidth = 26;
    params.lotDepth = 22;
    params.businesses = 2;
    const LabInterior two = PlanInterior(params);
    params.businesses = 3;
    const LabInterior three = PlanInterior(params);
    ASSERT_EQ(Shops(two.floors.front()), 2);
    ASSERT_EQ(Shops(three.floors.front()), 3);
    const std::vector<LabUnit>& before = two.floors.front().units;
    const std::vector<LabUnit>& after = three.floors.front().units;
    // Saves name homes by their place in the plan: the new shop comes last.
    ASSERT_EQ(after.size(), before.size() + 1);
    for (std::size_t unit = 0; unit < before.size(); ++unit) {
        EXPECT_EQ(IsShop(before[unit].kind), IsShop(after[unit].kind));
    }
    for (std::size_t a = 0; a < after.size(); ++a) {
        for (std::size_t b = a + 1; b < after.size(); ++b) {
            EXPECT_TRUE(Apart(after[a].rect, after[b].rect)) << a << " and " << b;
        }
    }
    ASSERT_EQ(two.floors.size(), three.floors.size());
    EXPECT_EQ(two.floors.back().units.size(), three.floors.back().units.size());
}

TEST(BusinessRooms, AGalleryMakesAGroundFloorHomeAShop) {
    KitParams params = DefaultsOf(LabStyle::Gallery);
    const LabInterior homes = PlanInterior(params);
    ASSERT_EQ(Shops(homes.floors.front()), 0);
    params.businesses = 1;
    const LabInterior shop = PlanInterior(params);
    EXPECT_EQ(Shops(shop.floors.front()), 1);
    ASSERT_EQ(shop.floors.front().units.size(), homes.floors.front().units.size());
    EXPECT_EQ(shop.floors.back().units.size(), homes.floors.back().units.size());
}

// REQ-335
TEST(BusinessRooms, TheSimulationCountsTheShelvesThatStandInAShop) {
    int shops = 0;
    int shelved = 0;
    for (std::uint64_t seed = 1; seed <= 3; ++seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 4000});
        for (const sim::Building& building : world.State().city.buildings) {
            const auto counted = ShopShelvesOf(building);
            if (counted.empty()) {
                continue;
            }
            const InteriorReplan replan = ReplanInterior(building, {});
            for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
                for (const RoomPlan& plan : RoomsOfFloor(building, replan, floor)) {
                    const auto found = std::ranges::find(counted, plan.room, [](const auto& each) { return each.first; });
                    if (found == counted.end()) {
                        continue;
                    }
                    const LabRect rect{plan.minimum.x, plan.maximum.x, plan.minimum.z, plan.maximum.z};
                    const auto places = ShelfPlaces(replan.reads.at(replan.floorRead.at(floor)).pieces, rect, floor);
                    EXPECT_EQ(std::ssize(places), found->second * 12) << building.name << " floor " << floor;
                    ++shops;
                    shelved += found->second > 0 ? 1 : 0;
                }
            }
        }
    }
    EXPECT_GT(shops, 30);
    EXPECT_EQ(shelved, shops) << "a shop has shelves, whatever its unit was drawn as";
}

TEST(BusinessRooms, EveryBusinessOfANewCityAndANewTownHasARoomNobodyWalksThrough) {
    int depots = 0;
    for (const bool town : {false, true}) {
        for (std::uint64_t seed = 1; seed <= 3; ++seed) {
            sim::WorldParams params{.seed = seed, .robots = town ? 30U : 1500U};
            if (town) {
                params.settings = sim::TownSettings();
            }
            const sim::World world = sim::World::Generate(params);
            for (const sim::Building& building : world.State().city.buildings) {
                if (HasKit(building.style)) {
                    ExpectOwnRooms(building);
                }
                depots += static_cast<int>(std::ranges::count(building.rooms, sim::RoomKind::CourierDepot, &sim::Room::kind));
            }
        }
    }
    EXPECT_GE(depots, 6);
}
