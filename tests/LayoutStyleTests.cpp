// Floor plans of every style (task R, step R3): built by hand the way the
// simulation fills a building, so every plate shape is laid out and walked,
// whatever the test cities happen to hold.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "FurnitureSpots.hpp"
#include "Interior.hpp"
#include "Plates.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;
using mechapunk::ChestWallsOf;
using mechapunk::Crosses;
using mechapunk::FloorPlan;
using mechapunk::NavPoint;
using mechapunk::RoomPlan;
using mechapunk::SourceOf;
using mechapunk::WallBox;
using mechapunk::WayOf;
using mechapunk::WaySource;

namespace {

constexpr float kChest = 1.2F;

constexpr std::array kStyles{
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,    sim::BuildingStyle::Terraced,
    sim::BuildingStyle::Gallery,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper, sim::BuildingStyle::TwinTowers,
    sim::BuildingStyle::Shed};

constexpr std::array kStores{sim::RoomKind::Bar,         sim::RoomKind::Diner,
                             sim::RoomKind::Shop,        sim::RoomKind::ChargingBay,
                             sim::RoomKind::RepairShop,  sim::RoomKind::Arcade,
                             sim::RoomKind::Clinic,      sim::RoomKind::BlackMarket,
                             sim::RoomKind::VacantStore};

constexpr std::array kTrades{"Smelting", "Assembly", "Service", "Kitchen", "Server", "Office"};

// A building of `style` filled the way the simulation fills one (task S5c):
// rooms read off the architect's plan - a workplace's open zones, a
// habitat's ground-floor shops and the homes of its floors - placed on the
// plate's bays as before so every plate shape is laid out and walked,
// whatever the test cities happen to hold.
//
// Restated 2026-12-09 (S5c): the room loop read the plate's counts
// (`WorkspacesOn`/`StoresOn`/`HomesOn`/`FitClass`); the plan's rooms are
// what generation makes now, so the fixture reads the plan (layout_tests
// links the sim). The plate still caps the rooms per floor - a workplace's
// zones at `WorkspacesOnFloor`' frames, the homes at `HomesOfFloor` - a
// room past them would stand in no frame. The `wanted` class parameter
// stays for the class loop below but no longer drives the fill - the plan
// cuts the homes' classes by demand - and every class still lays out
// through `HomeFloor` the same way, so the loop keeps its coverage of the
// plate shapes.
sim::Building Filled(sim::BuildingStyle style, sim::BuildingKind kind, std::uint32_t floors,
                     sim::ApartmentClass) {
    sim::Building building;
    building.id = sim::EntityId{17};
    building.kind = kind;
    building.style = style;
    building.floors = floors;
    std::uint64_t next = 1000;
    const auto add = [&](std::uint32_t floor, sim::RoomKind roomKind, std::string name,
                         std::uint32_t capacity, sim::ApartmentClass apartment,
                         std::uint32_t unit) {
        building.rooms.push_back({.id = sim::EntityId{next++},
                                  .name = std::move(name),
                                  .kind = roomKind,
                                  .floor = floor,
                                  .capacity = capacity,
                                  .apartmentClass = apartment,
                                  .unit = unit});
    };
    // The plan the generation of this building reads (task S5b/S5c): its
    // styles map to lab styles through the sim's own rules.
    const mechapunk::KitParams plan = kind == sim::BuildingKind::Workplace
                                          ? mechapunk::WorkplacePlanParams(building)
                                          : mechapunk::HabitatPlanParams(
                                                building,
                                                std::array<std::uint16_t, 4>{40, 30, 20, 10});
    const mechapunk::LabInterior interior = mechapunk::PlanInterior(plan);
    for (const mechapunk::LabFloorPlan& floorPlan : interior.floors) {
        const std::uint32_t floor = floorPlan.floor;
        if (floor >= floors) {
            break;
        }
        if (kind == sim::BuildingKind::Workplace) {
            // The rooms generation makes (task S5c): one per open zone, only
            // as many per floor as the view draws frames for
            // (`WorkspacesOnFloor`) - a zone past them would stand in no
            // frame and the layout could not draw it.
            const std::uint32_t frames = mechapunk::WorkspacesOnFloor(building, floor);
            std::uint32_t index = 0;
            for (const std::size_t zone : mechapunk::WorkspaceZonesOfFloor(floorPlan)) {
                if (index == frames) {
                    break;
                }
                const bool bar = floor == 0 && index == 1;
                // The workplace zones save no plan unit (generation leaves it
                // 0); the room the plan calls unit 0 stands in is unit 0.
                add(floor, bar ? sim::RoomKind::Bar : sim::RoomKind::Workspace,
                    std::string(kTrades.at((floor + index) % kTrades.size())) + " floor", 6,
                    sim::ApartmentClass::None, 0);
                ++index;
            }
        } else if (floor == 0) {
            // The stores read off the ground floor's shop units the way
            // generation does (CityBuildings.cpp): the unit's own index in
            // the plan's units, in shop order.
            std::uint32_t index = 0;
            for (std::size_t unit = 0; unit < floorPlan.units.size(); ++unit) {
                if (mechapunk::IsShop(floorPlan.units[unit].kind)) {
                    add(floor, kStores.at(index % kStores.size()), "Store", 10,
                        sim::ApartmentClass::None, static_cast<std::uint32_t>(unit));
                    ++index;
                }
            }
        } else {
            for (const auto& [unit, apartment] : mechapunk::HomesOfFloor(
                     building, floorPlan, floor)) {
                add(floor, sim::RoomKind::Apartment, "Home", 2, apartment,
                    static_cast<std::uint32_t>(unit));
            }
        }
    }
    return building;
}

bool OnPlate(const sim::Building& building, std::uint32_t floor, glm::vec3 point) {
    const auto rects = mechapunk::RectsOf(mechapunk::PlateOf(building, floor),
                                          mechapunk::CoreOf(building.style));
    return std::ranges::any_of(rects, [&](const mechapunk::PlateRect& rect) {
        return point.x >= rect.x0 - 0.35F && point.x <= rect.x1 + 0.35F &&
               point.z >= rect.z0 - 0.35F && point.z <= rect.z1 + 0.35F;
    });
}

// Every sim room has its plan, on the plate; every way out from its spots
// and its door passes walls only through doors and reaches the street. The
// ways run over the building's plan where the room saves a plan unit (task
// S6, step S6d), the old plate way for the rest; the walls a way passes are
// the plan's pieces or the plate's boxes, after its own source.
void Check(const sim::Building& building) {
    const mechapunk::CorePlace core = mechapunk::CoreOf(building.style);
    const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
    std::vector<FloorPlan> plans;
    for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
        FloorPlan plan = mechapunk::PlanFloor(building, floor);
        mechapunk::PatchFloorSpots(plan, building, replan, floor);
        plans.push_back(std::move(plan));
    }
    const std::string where = std::to_string(static_cast<int>(building.style)) + "/" +
                              std::to_string(static_cast<int>(building.kind)) + "/" +
                              std::to_string(building.floors);
    for (const sim::Room& room : building.rooms) {
        const auto planned = std::ranges::count_if(plans[room.floor].rooms,
                                                   [&](const RoomPlan& plan) {
                                                       return plan.room == room.id;
                                                   });
        EXPECT_EQ(planned, 1) << where << " floor " << room.floor;
    }
    for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
        // The walls of every floor a way from this floor can walk on: a
        // way's tail reaches the ground floor, and its legs are checked
        // against the walls of the floor the leg itself stands on (the
        // read `WayOut` routes with holds them all), after PlanWaysTests.
        std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf;
        if (floor < replan.floorRead.size()) {
            const mechapunk::InteriorRead& read =
                replan.reads.at(replan.floorRead.at(floor));
            wallsOf.resize(building.floors);
            for (std::uint32_t f = 0; f < building.floors; ++f) {
                wallsOf.at(f) = ChestWallsOf(read, f);
            }
        }
        for (const WallBox& box : plans[floor].boxes) {
            EXPECT_TRUE(OnPlate(building, floor, (box.minimum + box.maximum) * 0.5F))
                << where << " floor " << floor;
        }
        for (const RoomPlan& room : plans[floor].rooms) {
            EXPECT_TRUE(OnPlate(building, floor, (room.minimum + room.maximum) * 0.5F))
                << where << " floor " << floor;
            // Where robots stand, sit and lie is on the floor, not in the air
            // beside a setback (a penthouse's box may span an L).
            for (const mechapunk::Spot& spot : room.spots) {
                EXPECT_TRUE(OnPlate(building, floor, spot.position))
                    << where << " floor " << floor;
            }
            const sim::Room* simRoom = nullptr;
            for (const sim::Room& candidate : building.rooms) {
                if (candidate.id == room.room) {
                    simRoom = &candidate;
                }
            }
            const WaySource source = SourceOf(replan, floor, simRoom);
            for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                const std::vector<NavPoint> way =
                    WayOf(simRoom, replan, floor, room, spot, core);
                ASSERT_GE(way.size(), 2U);
                EXPECT_TRUE(way.back().outside) << where;
                EXPECT_EQ(way.back().floor, 0U) << where;
                for (std::size_t index = 1; index < way.size(); ++index) {
                    const NavPoint& a = way[index - 1];
                    const NavPoint& b = way[index];
                    if (a.floor != b.floor) {
                        EXPECT_EQ(a.floor, b.floor + 1) << where;
                        continue;
                    }
                    if (source.unit != nullptr) {
                        for (const mechapunk::KitPiece* piece : wallsOf.at(a.floor)) {
                            EXPECT_FALSE(
                                Crosses(a.position, b.position, piece->minimum,
                                         piece->maximum))
                                << where << " floor " << a.floor << " spot " << spot
                                << " leg " << index << " (" << a.position.x << ", "
                                << a.position.z << ") -> (" << b.position.x << ", "
                                << b.position.z << ")";
                        }
                    } else {
                        for (const WallBox& box : plans[a.floor].boxes) {
                            if (box.minimum.y <= kChest && box.maximum.y >= kChest) {
                                EXPECT_FALSE(Crosses(a.position, b.position, box))
                                    << where << " floor " << a.floor << " spot " << spot
                                    << " leg " << index << " (" << a.position.x << ", "
                                    << a.position.z << ") -> (" << b.position.x << ", "
                                    << b.position.z << ")";
                            }
                        }
                    }
                }
            }
        }
    }
}

}  // namespace

TEST(LayoutStyles, EveryStyleAndClassIsLaidOutAndWalkable) {
    for (const sim::BuildingStyle style : kStyles) {
        for (const std::uint32_t floors : {2U, 5U, 9U, 18U, 30U}) {
            for (const sim::ApartmentClass wanted :
                 {sim::ApartmentClass::Dorm, sim::ApartmentClass::Studio,
                  sim::ApartmentClass::OneBedroom, sim::ApartmentClass::TwoBedroom,
                  sim::ApartmentClass::Penthouse}) {
                Check(Filled(style, sim::BuildingKind::Habitat, floors, wanted));
            }
            Check(Filled(style, sim::BuildingKind::Workplace, floors, sim::ApartmentClass::None));
        }
    }
}

TEST(LayoutStyles, OutsideWallsFollowTheOutline) {
    // A deck-access block's upper floors stop at the deck: east of the core
    // no wall of theirs stands on the ground floor's street face.
    const sim::Building building =
        Filled(sim::BuildingStyle::Gallery, sim::BuildingKind::Habitat, 6,
               sim::ApartmentClass::Studio);
    const FloorPlan plan = mechapunk::PlanFloor(building, 3);
    const bool street = std::ranges::any_of(plan.boxes, [](const WallBox& box) {
        return box.minimum.x > -7.9F && box.minimum.z > 10.5F && box.maximum.y > 2.0F;
    });
    EXPECT_FALSE(street);
    // And a middle core's stairs stand in the middle.
    const sim::Building tower = Filled(sim::BuildingStyle::PointTower,
                                       sim::BuildingKind::Habitat, 12, sim::ApartmentClass::Studio);
    const FloorPlan middle = mechapunk::PlanFloor(tower, 4);
    const auto stairs = std::ranges::find_if(middle.props, [](const mechapunk::PlacedProp& prop) {
        return prop.kind == mechapunk::PropKind::Stairs;
    });
    ASSERT_NE(stairs, middle.props.end());
    EXPECT_LT(std::abs(stairs->position.x), 2.5F);
}
