// A floor's rooms read off the re-plan (`RoomsOfFloor`, task S6, steps S6c
// and S6f). The spots a room's occupants take come from the unit's
// furniture: every spot of a furnished home lies inside its unit's rectangle
// and clear of every wall of its floor, and the spots the room's residents
// take stand on the furniture - a bed and a place by day of its own for each
// sleeper, as `homeWalk` and `SpotFor` read them. Every room of every style's building has one plan, on the
// floor the cutaway draws (the kit's massing), with its ways out reaching the
// pavement; the sign hangs on a whole street face of that massing. The
// rooms in app/FloorRooms.cpp; the re-plan's alignment in
// InteriorCutTests.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "FloorRooms.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "KitLook.hpp"
#include "PlanWays.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

// The floor's wall pieces - outside walls, party walls and partitions - in
// lot metres, as the pieces carry them.
std::vector<const mechapunk::KitPiece*> WallsOf(const mechapunk::InteriorRead& read,
                                                std::uint32_t floor) {
    std::vector<const mechapunk::KitPiece*> walls;
    for (const mechapunk::KitPiece& piece : read.pieces) {
        if (piece.floor == floor &&
            (piece.kind == mechapunk::PieceKind::Wall ||
             piece.kind == mechapunk::PieceKind::Partition)) {
            walls.push_back(&piece);
        }
    }
    return walls;
}

bool Inside(const mechapunk::KitPiece& box, float x, float z) {
    return x > box.minimum.x && x < box.maximum.x && z > box.minimum.z &&
           z < box.maximum.z;
}

// The floor's rooms' plan of `room`, or null.
const mechapunk::RoomPlan* PlanOf(const std::vector<mechapunk::RoomPlan>& rooms,
                                  sim::EntityId room) {
    const auto found = std::ranges::find(rooms, room, &mechapunk::RoomPlan::room);
    return found != rooms.end() ? &*found : nullptr;
}

// Whether (x, z), lot-centred metres, stands on the floor the cutaway draws:
// one of the kit's masses of the building that holds `floor` (0.35 m slack,
// the way FloorRooms.cpp's `OnFloor` keeps spots on it).
bool OnDrawnFloor(const sim::Building& building, std::uint32_t floor, float x, float z,
                  float slack = 0.35F) {
    const mechapunk::KitParams params = mechapunk::PlanParamsOf(building);
    const float halfWidth = static_cast<float>(params.lotWidth) * 0.5F;
    const float halfDepth = static_cast<float>(params.lotDepth) * 0.5F;
    return std::ranges::any_of(mechapunk::MassingOf(params), [&](const mechapunk::Mass& mass) {
        return mass.firstFloor <= floor && floor < mass.endFloor &&
               x >= static_cast<float>(mass.x0) - halfWidth - slack &&
               x <= static_cast<float>(mass.x1) - halfWidth + slack &&
               z >= static_cast<float>(mass.z0) - halfDepth - slack &&
               z <= static_cast<float>(mass.z1) - halfDepth + slack;
    });
}

constexpr std::array kStyles{
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,    sim::BuildingStyle::Terraced,
    sim::BuildingStyle::Gallery,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper, sim::BuildingStyle::TwinTowers,
    sim::BuildingStyle::Shed};

// Whether a standing spot is just past the front of a bed, turned to it.
bool FacesABed(const mechapunk::InteriorRead& read, std::uint32_t floor, const mechapunk::Spot& spot) {
    const float yaw = spot.yawDegrees * 3.14159265F / 180.0F;
    const float x = spot.position.x + (std::sin(yaw) * 0.45F);
    const float z = spot.position.z + (std::cos(yaw) * 0.45F);
    return spot.pose == mechapunk::Pose::Standing && std::ranges::any_of(read.pieces, [&](const mechapunk::KitPiece& piece) {
               return piece.floor == floor && piece.kind == mechapunk::PieceKind::Furniture &&
                      (piece.ornament == mechapunk::Ornament::HospitalBed || piece.ornament == mechapunk::Ornament::BedSingle) &&
                      Inside(piece, x, z);
           });
}

}  // namespace

// Every spot of every furnished home lies inside its unit's rectangle and
// outside every wall of its floor - the bed on its piece, the overflow on
// the unit's free floor, the staff behind their counter.
TEST(FloorRooms, HomeSpotsLieInsideTheirUnit) {
    const sim::City city = Generate(11, 250);
    std::size_t checked = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        // A generated city holds no site: the re-plan reads at the
        // building's own height.
        const mechapunk::InteriorReplan replan =
            mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            const std::vector<mechapunk::RoomPlan> rooms =
                mechapunk::RoomsOfFloor(building, replan, floor);
            const std::vector<const mechapunk::KitPiece*> walls =
                WallsOf(replan.reads.at(replan.floorRead.at(floor)), floor);
            for (const sim::Room& room : building.rooms) {
                if (room.floor != floor ||
                    room.kind != sim::RoomKind::Apartment) {
                    continue;
                }
                for (const mechapunk::RoomPlan& roomPlan : rooms) {
                    if (roomPlan.room != room.id) {
                        continue;
                    }
                    ASSERT_TRUE(roomPlan.unit.has_value()) << room.name;
                    const mechapunk::LabRect rect =
                        mechapunk::UnitRectOf(replan, floor, *roomPlan.unit);
                    for (const mechapunk::Spot& spot : roomPlan.spots) {
                        ++checked;
                        EXPECT_GE(spot.position.x, rect.x0) << room.name;
                        EXPECT_LE(spot.position.x, rect.x1) << room.name;
                        EXPECT_GE(spot.position.z, rect.z0) << room.name;
                        EXPECT_LE(spot.position.z, rect.z1) << room.name;
                        for (const mechapunk::KitPiece* wall : walls) {
                            EXPECT_FALSE(
                                Inside(*wall, spot.position.x,
                                       spot.position.z))
                                << room.name;
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(checked, 0U);
}

// Residents asleep stand on beds: every lying spot of an apartment is on a
// bed piece, above the floor, and a room whose unit holds a bed keeps the
// order `homeWalk` and `SpotFor` read - the bed first.
TEST(FloorRooms, ApartmentSpotsLieOnTheirFurniture) {
    const sim::City city = Generate(1, 5000);
    std::size_t checked = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        const mechapunk::InteriorReplan replan =
            mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            const std::vector<mechapunk::RoomPlan> patched =
                mechapunk::RoomsOfFloor(building, replan, floor);
            const mechapunk::InteriorRead& read =
                replan.reads.at(replan.floorRead.at(floor));
            for (const sim::Room& room : building.rooms) {
                if (room.floor != floor ||
                    room.kind != sim::RoomKind::Apartment) {
                    continue;
                }
                const mechapunk::RoomPlan* roomPlan = PlanOf(patched, room.id);
                ASSERT_NE(roomPlan, nullptr) << room.name;
                ASSERT_FALSE(roomPlan->spots.empty()) << room.name;
                bool bedFound = false;
                for (const mechapunk::Spot& spot : roomPlan->spots) {
                    if (spot.pose != mechapunk::Pose::Lying) {
                        continue;
                    }
                    bedFound = true;
                    EXPECT_GT(spot.position.y, 0.5F) << room.name;
                    bool onBed = false;
                    for (const mechapunk::KitPiece& piece : read.pieces) {
                        if (piece.floor == room.floor &&
                            piece.kind == mechapunk::PieceKind::Furniture &&
                            (piece.ornament == mechapunk::Ornament::Bed ||
                             piece.ornament == mechapunk::Ornament::BedSingle ||
                             piece.ornament ==
                                 mechapunk::Ornament::HospitalBed) &&
                            Inside(piece, spot.position.x,
                                   spot.position.z)) {
                            onBed = true;
                        }
                    }
                    EXPECT_TRUE(onBed) << room.name;
                }
                // REQ-332: a bed and a place of its own by day for each
                // who sleeps here, and no two in one place.
                EXPECT_TRUE(bedFound) << room.name;
                ASSERT_GE(roomPlan->spots.size(), 2U * room.capacity) << room.name;
                for (std::size_t one = 0; one < 2U * room.capacity; ++one) {
                    EXPECT_EQ(roomPlan->spots.at(one).pose == mechapunk::Pose::Lying, one % 2 == 0) << room.name << " " << one;
                    for (std::size_t other = 0; other < one; ++other) {
                        EXPECT_GT(glm::distance(roomPlan->spots.at(one).position, roomPlan->spots.at(other).position), 0.3F) << room.name;
                    }
                }
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 0U);
}

// Every room of every style's building, filled the way the simulation fills
// one (`Filled`), has one plan on its floor, a real tile, and stands on the
// floor the cutaway draws - its tile's middle and every spot of it - and
// every way out of it, from each spot and from its door, reaches the
// pavement of the ground floor one flight at a time without crossing a wall
// at chest height (after LayoutStyleTests' sweep over the plate shapes,
// restated over the re-plan in S6f).
TEST(FloorRooms, EveryStyleIsLaidOutOnTheDrawnFloorAndWalkable) {
    std::size_t ways = 0;
    for (const sim::BuildingStyle style : kStyles) {
        for (const std::uint32_t floors : {2U, 5U, 9U, 18U, 30U}) {
            for (const sim::BuildingKind kind :
                 {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
                const sim::Building building = mechapunk::Filled(style, kind, floors);
                const std::string where = std::to_string(static_cast<int>(style)) + "/" +
                                          std::to_string(static_cast<int>(kind)) + "/" +
                                          std::to_string(floors);
                const mechapunk::InteriorReplan replan =
                    mechapunk::ReplanInterior(building, {});
                for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
                    const std::vector<mechapunk::RoomPlan> rooms =
                        mechapunk::RoomsOfFloor(building, replan, floor);
                    for (const sim::Room& room : building.rooms) {
                        if (room.floor == floor) {
                            EXPECT_EQ(std::ranges::count(rooms, room.id,
                                                         &mechapunk::RoomPlan::room),
                                      1)
                                << where << " floor " << floor;
                        }
                    }
                    std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf(building.floors);
                    if (floor < replan.floorRead.size()) {
                        const mechapunk::InteriorRead& read =
                            replan.reads.at(replan.floorRead.at(floor));
                        for (std::uint32_t f = 0; f < building.floors; ++f) {
                            wallsOf.at(f) = mechapunk::ChestWallsOf(read, f);
                        }
                    }
                    for (const mechapunk::RoomPlan& room : rooms) {
                        EXPECT_LT(room.minimum.x, room.maximum.x) << where;
                        EXPECT_LT(room.minimum.z, room.maximum.z) << where;
                        const glm::vec3 middle = (room.minimum + room.maximum) * 0.5F;
                        EXPECT_TRUE(OnDrawnFloor(building, floor, middle.x, middle.z))
                            << where << " floor " << floor;
                        for (const mechapunk::Spot& spot : room.spots) {
                            EXPECT_TRUE(
                                OnDrawnFloor(building, floor, spot.position.x, spot.position.z))
                                << where << " floor " << floor;
                        }
                        for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                            const std::vector<mechapunk::NavPoint> way =
                                mechapunk::WayOutOf(replan, floor, room, spot);
                            ++ways;
                            ASSERT_GE(way.size(), 2U) << where << " floor " << floor;
                            EXPECT_EQ(way.front().floor, floor) << where;
                            EXPECT_TRUE(way.back().outside) << where;
                            EXPECT_EQ(way.back().floor, 0U) << where;
                            for (std::size_t index = 1; index < way.size(); ++index) {
                                const mechapunk::NavPoint& a = way[index - 1];
                                const mechapunk::NavPoint& b = way[index];
                                if (a.floor != b.floor) {
                                    // One flight at a time, where the floor
                                    // has a core to hold a stair: a plan
                                    // whose core fits nowhere has none to
                                    // take (LabInteriorWork.cpp's PlaceCore).
                                    const mechapunk::LabFloorPlan* plan =
                                        mechapunk::FloorPlanOf(replan, a.floor);
                                    if (plan != nullptr && plan->core.Width() >= 1.0F) {
                                        EXPECT_EQ(a.floor, b.floor + 1)
                                            << where << " floor " << floor << " spot " << spot;
                                    }
                                    continue;
                                }
                                for (const mechapunk::KitPiece* piece : wallsOf.at(a.floor)) {
                                    EXPECT_FALSE(mechapunk::Crosses(a.position, b.position,
                                                                    piece->minimum,
                                                                    piece->maximum))
                                        << where << " floor " << a.floor << " spot " << spot
                                        << " unit " << (room.unit ? static_cast<int>(*room.unit) : -1)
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
    EXPECT_GT(ways, 1000U);
}

// The rooms' units (`RoomUnitsOf`): no two rooms of a floor share a unit, a
// home stands in a unit of its own class, any other room in a shop or an
// open workspace zone, and a room keeps the unit it saves wherever that one
// fits - a generated city's rooms save the units generation gave them, so
// every one of theirs is kept.
TEST(FloorRooms, RoomsKeepTheirUnitsAndShareNone) {
    const sim::City city = Generate(11, 250);
    std::size_t kept = 0;
    for (const sim::Building& building : city.buildings) {
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {}, false);
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, floor);
            if (plan == nullptr) {
                continue;
            }
            std::set<std::uint32_t> held;
            for (const mechapunk::RoomUnit& unit : mechapunk::RoomUnitsOf(building, *plan)) {
                if (!unit.unit.has_value()) {
                    continue;
                }
                EXPECT_TRUE(held.insert(*unit.unit).second) << building.name;
                ASSERT_LT(*unit.unit, plan->units.size()) << building.name;
                const auto found = std::ranges::find(building.rooms, unit.room, &sim::Room::id);
                ASSERT_NE(found, building.rooms.end());
                const sim::Room* room = &*found;
                ASSERT_NE(room, nullptr);
                // The lamps go by it, too: never a room of another floor.
                EXPECT_EQ(room->floor, floor) << building.name;
                const mechapunk::LabUnit& lab = plan->units.at(*unit.unit);
                if (room->kind == sim::RoomKind::Apartment) {
                    EXPECT_EQ(mechapunk::ClassOf(lab.kind), room->apartmentClass)
                        << building.name << " " << room->name;
                    EXPECT_EQ(*unit.unit, room->unit) << building.name << " " << room->name;
                    ++kept;
                } else {
                    // A venue building's rooms stand in its halls (task S8c),
                    // a mall's stores in its shops and kiosks (task Z3).
                    EXPECT_TRUE(mechapunk::IsShop(lab.kind) || lab.kind == mechapunk::LabSpace::Kiosk ||
                                mechapunk::IsWorkspaceZone(lab.kind) ||
                                lab.kind == mechapunk::LabSpace::Cinema ||
                                lab.kind == mechapunk::LabSpace::Auditorium ||
                                (room->kind == sim::RoomKind::CrewRoom && lab.kind == mechapunk::LabSpace::Lobby))
                        << building.name << " " << room->name;
                }
            }
        }
    }
    EXPECT_GT(kept, 0U);
}

// The sign hangs on a whole street face of the drawn massing (after
// MassingTests' sign test, restated over the kit's massing in S6f): above
// the ground, below the top, and the floor it hangs at holds a mass at the
// street front across the lot's middle.
TEST(FloorRooms, TheSignHangsOnAWholeStreetFace) {
    for (const sim::BuildingStyle style : kStyles) {
        for (const std::uint32_t floors : {1U, 4U, 12U, 30U}) {
            sim::Building building;
            building.id = sim::EntityId{2};
            building.kind = sim::BuildingKind::Habitat;
            building.style = style;
            building.floors = floors;
            const mechapunk::KitParams params = mechapunk::PlanParamsOf(building);
            const float sign = mechapunk::SignHeightMeters(params);
            EXPECT_GT(sign, 0.0F);
            const auto floor = static_cast<std::uint32_t>(sign / params.floorHeight);
            const std::vector<mechapunk::Mass> masses = mechapunk::MassingOf(params);
            ASSERT_FALSE(masses.empty());
            const auto front = std::ranges::max(masses, {}, &mechapunk::Mass::z1).z1;
            EXPECT_TRUE(std::ranges::any_of(masses, [&](const mechapunk::Mass& mass) {
                return mass.z1 == front && mass.firstFloor <= floor && floor < mass.endFloor;
            })) << static_cast<int>(style) << " " << floors;
        }
    }
}

// A workplace's beds are stood at, facing them; guests and residents lie in
// theirs.
// REQ-361
TEST(FloorRooms, WorkersStandAtTheBedsAndOnlyGuestsAndResidentsLie) {
    std::size_t facing = 0;
    std::size_t guestBeds = 0;
    std::size_t homeBeds = 0;
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 4000});
    for (const sim::Building& building : world.State().city.buildings) {
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
            for (const mechapunk::RoomPlan& plan : mechapunk::RoomsOfFloor(building, replan, floor)) {
                const sim::Room& room = *std::ranges::find(building.rooms, plan.room, &sim::Room::id);
                for (const mechapunk::Spot& spot : plan.spots) {
                    const bool lies = spot.pose == mechapunk::Pose::Lying;
                    if (room.kind == sim::RoomKind::Workspace) {
                        EXPECT_FALSE(lies) << building.name << ": " << room.name;
                        facing += FacesABed(read, floor, spot) ? 1U : 0U;
                    } else if (room.kind == sim::RoomKind::Clinic) {
                        guestBeds += lies ? 1U : 0U;
                    } else if (room.kind == sim::RoomKind::Apartment) {
                        homeBeds += lies ? 1U : 0U;
                    }
                }
            }
        }
    }
    EXPECT_GT(facing, 20U);
    EXPECT_GT(guestBeds, 0U);
    EXPECT_GT(homeBeds, 0U);
}
