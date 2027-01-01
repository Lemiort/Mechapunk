// REQ-329: the rooms of a generated city that show goods on their floor.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "CartonRooms.hpp"
#include "KitLook.hpp"
#include "ShelfGoods.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

using namespace mechapunk;

namespace {

sim::StockCounts Full() {
    // A full storage: 200 units of space, of five kinds.
    sim::StockCounts stock{};
    for (const sim::ItemKind kind : {sim::ItemKind::Meal, sim::ItemKind::Snack, sim::ItemKind::Coolant, sim::ItemKind::Cup}) {
        stock.at(static_cast<std::size_t>(kind)) = 40;
    }
    stock.at(static_cast<std::size_t>(sim::ItemKind::BodyPart)) = 4;
    return stock;
}

CartonLoad Load(const sim::Building& building, std::uint32_t floor, const StoredGoods& goods) {
    const InteriorReplan replan = ReplanInterior(building, {});
    KitParams outside = PlanParamsOf(building);
    outside.interiors = false;
    return CartonsInRooms(building, replan, GenerateBuilding(outside), RoomsOfFloor(building, replan, floor), floor, goods);
}

}  // namespace

TEST(CartonRooms, EveryMakerCustomsAndDepotOfACityHasRoomForItsBoxes) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 5000});
    int makers = 0;
    int depots = 0;
    int customs = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        StoredGoods goods;
        std::set<std::uint32_t> floors;
        for (const sim::Room& room : building.rooms) {
            if (sim::MakesGoods(room)) {
                goods.rooms.emplace_back(room.id.value, Full());
                floors.insert(room.floor);
                ++makers;
            } else if (room.kind == sim::RoomKind::Customs) {
                goods.rooms.emplace_back(room.id.value, world.State().trade.customs);
                floors.insert(room.floor);
                ++customs;
            }
        }
        const bool hall = building.style == sim::BuildingStyle::Factory || building.style == sim::BuildingStyle::Shed;
        if (!goods.rooms.empty()) {
            std::size_t boxes = 0;
            for (const std::uint32_t floor : hall ? std::set<std::uint32_t>{0} : floors) {
                boxes += Load(building, floor, goods).cartons.size();
            }
            if (building.style == sim::BuildingStyle::CityHall) {
                EXPECT_GT(boxes, 200U);
            } else {
                EXPECT_EQ(boxes, goods.rooms.size() * 20) << building.name << ", style " << static_cast<int>(building.style);
            }
        }
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::CourierDepot) {
                const CartonLoad load = Load(building, room.floor, {.rooms = {}, .empties = {{room.id.value, 4}}});
                EXPECT_EQ(load.cartons.size(), 4U) << building.name;
                ++depots;
            }
        }
    }
    EXPECT_GT(makers, 5);
    EXPECT_GT(depots, 0);
    EXPECT_EQ(customs, 1);
}

TEST(CartonRooms, AFactorysHallHasTheGoodsOfAllItsFloors) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 5000});
    const auto& buildings = world.State().city.buildings;
    const auto factory = std::ranges::find_if(buildings, [](const sim::Building& each) {
        return each.style == sim::BuildingStyle::Factory && each.floors > 1 && std::ranges::any_of(each.rooms, sim::MakesGoods);
    });
    ASSERT_NE(factory, buildings.end());
    StoredGoods goods;
    for (const sim::Room& room : factory->rooms) {
        if (sim::MakesGoods(room)) {
            goods.rooms.emplace_back(room.id.value, Full());
        }
    }
    for (const std::uint32_t floor : {0U, 1U}) {
        const CartonLoad load = Load(*factory, floor, goods);
        EXPECT_EQ(load.cartons.size(), goods.rooms.size() * 20);
        EXPECT_TRUE(std::ranges::all_of(load.cartons, [](const PlacedCarton& each) { return each.floor == 0; }));
    }
}

// REQ-334: a bar that took over the hall of a shed whose other rooms still
// make goods has its pallets beside theirs, not in them.
TEST(CartonRooms, ABarInTheMakersHallStandsItsGoodsBesideTheirs) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 5000});
    int checked = 0;
    for (sim::Building building : world.State().city.buildings) {
        const InteriorReplan replan = ReplanInterior(building, {});
        const auto floor = RoomsOfFloor(building, replan, 0);
        const auto maker = std::ranges::find_if(building.rooms, [](const sim::Room& room) { return room.floor == 0 && sim::MakesGoods(room); });
        if (building.style != sim::BuildingStyle::Factory || maker == building.rooms.end()) {
            continue;
        }
        const sim::EntityId bar = maker->id;
        sim::Room second = *maker;
        second.id = sim::EntityId{999999999};
        second.floor = building.floors - 1;
        maker->kind = sim::RoomKind::Bar;
        building.rooms.push_back(second);
        const CartonLoad load = Load(building, 0, {.rooms = {{bar.value, Full()}, {second.id.value, Full()}}, .empties = {}});
        for (std::size_t a = 0; a < load.pallets.size(); ++a) {
            for (std::size_t b = a + 1; b < load.pallets.size(); ++b) {
                EXPECT_FALSE(load.pallets[a].top == load.pallets[b].top) << building.name;
            }
        }
        checked += load.pallets.size() > 1 ? 1 : 0;
    }
    EXPECT_GT(checked, 0);
}

// REQ-339: a company's office has shelves for its supplies, and no other
// office stands among bare ones.
TEST(CartonRooms, AnOfficesSuppliesStandOnItsShelves) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 10000});
    int offices = 0;
    int shelved = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        const InteriorReplan replan = ReplanInterior(building, {});
        for (const sim::Room& room : building.rooms) {
            if (!sim::IsOffice(room) && room.kind != sim::RoomKind::CivicOffice) {
                continue;
            }
            const auto plans = RoomsOfFloor(building, replan, room.floor);
            const auto plan = std::ranges::find(plans, room.id, &RoomPlan::room);
            ASSERT_NE(plan, plans.end()) << building.name << " " << room.name;
            const auto& pieces = replan.reads.at(replan.floorRead.at(room.floor)).pieces;
            const auto places = ShelfPlaces(pieces, {plan->minimum.x, plan->maximum.x, plan->minimum.z, plan->maximum.z}, room.floor);
            if (!sim::IsOffice(room)) {
                EXPECT_TRUE(places.empty()) << building.name << " " << room.name;
                continue;
            }
            ++offices;
            shelved += places.empty() ? 0 : 1;
            sim::StockCounts stock{};
            for (const sim::Item& item : world.ItemsAt(room.id)) {
                stock.at(static_cast<std::size_t>(item.kind)) += item.count;
            }
            const CartonLoad load = Load(building, room.floor, {.rooms = {{room.id.value, stock}}, .empties = {}});
            EXPECT_GT(load.cartons.size(), 0U) << building.name << " " << room.name;
            EXPECT_TRUE(std::ranges::all_of(load.cartons, [&](const PlacedCarton& each) { return each.floor == room.floor; }));
        }
    }
    EXPECT_GT(offices, 20);
    EXPECT_GE(shelved * 100, offices * 90) << shelved << " of " << offices;
}
