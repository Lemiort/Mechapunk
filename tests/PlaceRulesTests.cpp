// Where things stand in the drawn city: robots at their furniture, the street
// door, homes on their bays, ways out by the core, a hall's way to the street,
// the station roof on its platform, and a robot's gang colour.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <set>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "BuildingKit.hpp"
#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "MetroDraws.hpp"
#include "PlanWays.hpp"
#include "RobotAssets.hpp"
#include "SimulationHost.hpp"
#include "StreetDoor.hpp"
#include "StreetFront.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"

namespace sim = mechapunk::sim;
using mechapunk::KitPiece;
using mechapunk::LabStyle;
using mechapunk::Ornament;

namespace {

mechapunk::KitParams SmallestOf(LabStyle style) {
    const mechapunk::StyleRules& rules = mechapunk::RulesOf(style);
    mechapunk::KitParams params = mechapunk::DefaultsOf(style);
    params.lotWidth = rules.minWidth;
    params.lotDepth = rules.minDepth;
    return mechapunk::Clamped(params);
}

const KitPiece* PortalOf(const std::vector<KitPiece>& pieces) {
    const auto found = std::ranges::find(pieces, Ornament::Portal, &KitPiece::ornament);
    return found != pieces.end() ? &*found : nullptr;
}

}  // namespace

// Every spot that is not free floor belongs to a piece of furniture: lying on
// a bed, sitting on a seat, standing at a desk, bench or machine, and the
// staff behind a counter, on the side its front does not face.
// REQ-136
TEST(PlaceRules, RobotsTakeTheirPlacesAtTheFurniture) {
    std::map<Ornament, std::size_t> used;
    std::size_t staff = 0;
    std::size_t wardStaff = 0;
    std::size_t typists = 0;
    std::map<mechapunk::RobotTask, std::size_t> tasks;
    const sim::World world = sim::World::Generate({.seed = 11, .robots = 500});
    for (const sim::Building& building : world.State().city.buildings) {
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            std::vector<const KitPiece*> furniture;
            for (const KitPiece& piece : replan.reads.at(replan.floorRead.at(floor)).pieces) {
                if (piece.floor == floor && piece.kind == mechapunk::PieceKind::Furniture) {
                    furniture.push_back(&piece);
                }
            }
            for (const mechapunk::RoomPlan& room : mechapunk::RoomsOfFloor(building, replan, floor)) {
                for (std::size_t index = 0; index < room.spots.size(); ++index) {
                    const mechapunk::Spot& spot = room.spots[index];
                    const bool behindCounter = index + room.staffSpots >= room.spots.size();
                    ++tasks[spot.task];
                    const KitPiece* at = nullptr;
                    for (const KitPiece* piece : furniture) {
                        const glm::vec3 middle = (piece->minimum + piece->maximum) * 0.5F;
                        const bool machine = piece->ornament == Ornament::Machine || piece->ornament == Ornament::Workbench;
                        if (machine || piece->ornament == Ornament::Desk) {
                            // Nobody stands in one: a robot works before it.
                            const bool inside = spot.position.x > piece->minimum.x && spot.position.x < piece->maximum.x &&
                                                spot.position.z > piece->minimum.z && spot.position.z < piece->maximum.z;
                            EXPECT_FALSE(inside) << building.name;
                        }
                        if (behindCounter || machine) {
                            const bool counter = machine || piece->ornament == Ornament::ShopCounter ||
                                                 piece->ornament == Ornament::BarCounter ||
                                                 piece->ornament == Ornament::FoodCounter;
                            // Its yaw is the way the counter faces: the counter is before it.
                            const float yaw = spot.yawDegrees * 3.14159265F / 180.0F;
                            const glm::vec3 to = middle - spot.position;
                            const float ahead = (to.x * std::sin(yaw)) + (to.z * std::cos(yaw));
                            const float aside = (to.x * std::cos(yaw)) - (to.z * std::sin(yaw));
                            // An arm before its panel; a bench at a step.
                            const bool panel = piece->ornament == Ornament::Machine;
                            const bool reached = !machine || (panel ? ahead > 1.0F : ahead < 1.0F);
                            if (counter && reached && machine != behindCounter && ahead > 0.0F && ahead < 2.0F && std::abs(std::abs(aside) - (panel ? 0.7F : 0.0F)) < 0.01F) {
                                at = piece;
                            }
                        } else if (std::abs(middle.x - spot.position.x) < 0.001F &&
                                   std::abs(middle.z - spot.position.z) < 0.001F) {
                            at = piece;
                        }
                    }
                    if (behindCounter && sim::IsWard(std::ranges::find(building.rooms, room.room, &sim::Room::id)->kind)) {
                        // REQ-369
                        EXPECT_EQ(spot.task, mechapunk::RobotTask::Bed) << building.name;
                        EXPECT_EQ(spot.pose, mechapunk::Pose::Standing) << building.name;
                        ++wardStaff;
                        continue;
                    }
                    if (behindCounter) {
                        ASSERT_NE(at, nullptr) << building.name << ": staff at no counter";
                        EXPECT_EQ(spot.task, mechapunk::RobotTask::Counter) << building.name;
                        ++staff;
                        continue;
                    }
                    if (at == nullptr) {
                        // Free floor, or by a shelf, an arcade machine or a ward's bed:
                        // nobody lies or sits there.
                        EXPECT_EQ(spot.pose, mechapunk::Pose::Standing) << building.name;
                        EXPECT_NE(spot.task, mechapunk::RobotTask::Machine) << building.name;
                        EXPECT_NE(spot.task, mechapunk::RobotTask::Bench) << building.name;
                        EXPECT_NE(spot.task, mechapunk::RobotTask::Counter) << building.name;
                        EXPECT_FALSE(IsSeated(spot.task)) << building.name;
                        continue;
                    }
                    ++used[at->ornament];
                    typists += spot.task == mechapunk::RobotTask::Desk ? 1U : 0U;
                    // REQ-366
                    if (at->ornament == Ornament::Machine || at->ornament == Ornament::Workbench) {
                        EXPECT_EQ(spot.task, at->ornament == Ornament::Machine ? mechapunk::RobotTask::Machine : mechapunk::RobotTask::Bench)
                            << building.name;
                    }
                    switch (at->ornament) {
                        case Ornament::Bed:
                        case Ornament::BedSingle:
                        case Ornament::HospitalBed:
                            EXPECT_EQ(spot.pose, mechapunk::Pose::Lying) << building.name;
                            break;
                        case Ornament::Sofa:
                        case Ornament::Chair:
                        case Ornament::SeatRow:
                        case Ornament::Bench:
                        case Ornament::Stool:
                            EXPECT_EQ(spot.pose, mechapunk::Pose::Sitting) << building.name;
                            break;
                        default:
                            EXPECT_EQ(spot.pose, mechapunk::Pose::Standing) << building.name;
                    }
                }
            }
        }
    }
    EXPECT_GT(staff, 0U);
    EXPECT_GT(wardStaff, 0U);
    EXPECT_GT(used[Ornament::BedSingle] + used[Ornament::Bed], 0U);
    EXPECT_GT(used[Ornament::Chair] + used[Ornament::Sofa], 0U);
    EXPECT_GT(used[Ornament::Workbench], 0U);
    EXPECT_GT(used[Ornament::Machine], 0U);
    EXPECT_GT(typists, 0U);
    // REQ-367
    EXPECT_GT(tasks[mechapunk::RobotTask::Table], 0U);
    EXPECT_GT(tasks[mechapunk::RobotTask::Shelf], 0U);
    EXPECT_GT(tasks[mechapunk::RobotTask::Arcade], 0U);
}

// The street door stands where the plan asks for it, and in the middle of the
// front with nothing asked.
TEST(PlaceRules, TheStreetDoorStandsWhereThePlanPutsIt) {
    mechapunk::KitParams params = mechapunk::DefaultsOf(LabStyle::Slab);
    params.lotWidth = 40;
    params = mechapunk::Clamped(params);
    const auto middleOf = [&] {
        const auto pieces = mechapunk::GenerateBuilding(params);
        const KitPiece* portal = PortalOf(pieces);
        EXPECT_NE(portal, nullptr);
        return portal != nullptr ? (portal->minimum.x + portal->maximum.x) * 0.5F : -1000.0F;
    };
    const float half = static_cast<float>(params.lotWidth) * 0.5F;
    EXPECT_NEAR(middleOf(), 0.0F, 0.01F);
    params.doorX = 12.0F;
    EXPECT_NEAR(middleOf(), 12.0F - half, 0.01F);
}

// Whoever leaves a building by its core steps out at the door drawn on its
// front, wherever along the front the core stands.
// REQ-113
TEST(PlaceRules, RobotsStepOutAtTheDrawnStreetDoor) {
    std::map<LabStyle, std::size_t> doors;
    std::size_t offCentre = 0;
    // Ten cities: a city of this size draws its workplaces from many types, and
    // half of them have no precinct.
    for (std::uint64_t seed = 11; seed <= 20; ++seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 800});
        for (const sim::Building& building : world.State().city.buildings) {
            const mechapunk::KitParams drawn = mechapunk::DrawnParamsOf(building);
            const auto pieces = mechapunk::GenerateBuilding(drawn);
            const KitPiece* portal = PortalOf(pieces);
            if (portal == nullptr) {
                continue;  // A glass front all along, or a hall's own entrance.
            }
            ++doors[drawn.style];
            const float door = (portal->minimum.x + portal->maximum.x) * 0.5F;
            offCentre += std::abs(door) > 0.5F ? 1 : 0;
            const float half = static_cast<float>(drawn.lotWidth) * 0.5F;
            const auto masses = mechapunk::MassingOf(drawn);
            EXPECT_TRUE(std::ranges::any_of(masses, [&](const mechapunk::Mass& mass) {
                return mass.firstFloor == 0 && mass.z1 == drawn.lotDepth &&
                       static_cast<float>(mass.x0) - half <= portal->minimum.x + 0.01F &&
                       static_cast<float>(mass.x1) - half >= portal->maximum.x - 0.01F;
            })) << building.name << ": the door hangs past its wall";
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {}, false);
            // Over City Hall's top halls are only their air and the clock's works.
            const std::uint32_t walked =
                drawn.style == LabStyle::CityHall ? mechapunk::kCityHallHallFloor + 1 : building.floors;
            for (std::uint32_t floor = 0; floor < walked; ++floor) {
                const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
                const auto fromCore = mechapunk::WayFromCore(read.params, read.interior, floor);
                if (!fromCore.empty()) {
                    EXPECT_NEAR(fromCore.back().position.x, door, 0.01F) << building.name << " floor " << floor;
                }
                const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, floor);
                if (plan == nullptr || floor == 0) {
                    continue;  // The ground floor's shops and homes have doors of their own.
                }
                for (const mechapunk::LabUnit& unit : plan->units) {
                    const auto way = mechapunk::WayOut(read.params, read.interior, floor, unit, std::nullopt);
                    ASSERT_FALSE(way.empty());
                    EXPECT_NEAR(way.back().position.x, door, 0.01F) << building.name << " floor " << floor;
                }
            }
        }
    }
    EXPECT_GT(doors.size(), 5U);
    EXPECT_GT(offCentre, 0U);
    EXPECT_GT(doors[LabStyle::PoliceStation], 0U);
}

// The ground floor's shops, homes and halls have doors of their own, built
// into the wall wherever a way out ends: an opening nothing else stands in - no
// pillar, wall, window or fin - with one leaf's depth of door in it and a frame
// at both sides and over it. The cutaway of the ground floor shows them whole.
// A door in a glass front is glass.
// REQ-113
TEST(PlaceRules, EveryWayOutOfTheGroundFloorHasADoorBuiltIntoItsWall) {
    using mechapunk::PieceKind;
    mechapunk::KitMeshes meshes;
    meshes.bounds.at(static_cast<std::size_t>(Ornament::Door)) = mechapunk::KitMeshBounds{};
    std::set<LabStyle> styles;
    std::size_t several = 0;
    std::size_t glazed = 0;
    std::size_t panelled = 0;
    for (const std::uint64_t seed : {11U, 12U, 13U}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 800});
        for (const sim::Building& building : world.State().city.buildings) {
            const mechapunk::KitParams drawn = mechapunk::DrawnParamsOf(building);
            const auto pieces = mechapunk::GenerateBuilding(drawn);
            const auto cut = mechapunk::CutPieces(pieces, 0, drawn, meshes);
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {}, false);
            const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, 0);
            if (plan == nullptr) {
                continue;
            }
            const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.front());
            styles.insert(drawn.style);
            several += drawn.streetDoors.size() > 1 ? 1 : 0;
            std::vector<std::vector<mechapunk::NavPoint>> ways{mechapunk::WayFromCore(read.params, read.interior, 0)};
            for (const mechapunk::LabUnit& unit : plan->units) {
                ways.push_back(mechapunk::WayOut(read.params, read.interior, 0, unit, std::nullopt));
                ASSERT_FALSE(ways.back().empty());
            }
            const std::string where = building.name + " style " + std::to_string(static_cast<int>(drawn.style));
            for (const auto& way : ways) {
                if (way.empty()) {
                    continue;
                }
                const float x = way.back().position.x;
                for (const auto* shown : {&pieces, &cut}) {
                    const std::string how = where + " x " + std::to_string(x) + (shown == &cut ? ", cut open" : ", whole");
                    // The leaf a robot walks through, at the height of its chest.
                    constexpr float kChest = 1.2F;
                    std::vector<const KitPiece*> leaf;
                    float left = -1000.0F;
                    float right = 1000.0F;
                    bool head = false;
                    // A glass front's own pane is the glass of the doors in it.
                    const auto glassOfDoor = [&](const KitPiece& piece) {
                        return (piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama) &&
                               piece.doorTo > piece.doorFrom && piece.maximum.x - piece.minimum.x >= 0.85F;
                    };
                    for (const KitPiece& piece : *shown) {
                        if (!piece.door && !glassOfDoor(piece)) {
                            continue;
                        }
                        const bool deep = piece.maximum.z - piece.minimum.z > drawn.wallThickness;
                        const bool across = piece.minimum.x < x + 0.01F && piece.maximum.x > x - 0.01F;
                        if (deep && across && piece.minimum.y > 2.0F) {
                            head = true;
                        } else if (deep && piece.minimum.y < 1.0F) {
                            if (piece.maximum.x <= x) {
                                left = std::max(left, piece.maximum.x);
                            }
                            if (piece.minimum.x >= x) {
                                right = std::min(right, piece.minimum.x);
                            }
                        } else if (across && piece.minimum.y < kChest && piece.maximum.y > kChest) {
                            leaf.push_back(&piece);
                        }
                    }
                    ASSERT_FALSE(leaf.empty()) << how;
                    EXPECT_TRUE(head) << how;
                    EXPECT_LT(x - left, 1.6F) << how;
                    EXPECT_LT(right - x, 1.6F) << how;
                    EXPECT_GE(right - left, 0.85F) << how;
                    const float z0 = std::ranges::min(leaf, {}, [](const KitPiece* p) { return p->minimum.z; })->minimum.z;
                    const float z1 = std::ranges::max(leaf, {}, [](const KitPiece* p) { return p->maximum.z; })->maximum.z;
                    EXPECT_LT(z1 - z0, 0.13F) << how << ": more than one leaf deep";
                    if (shown == &pieces) {
                        ++(leaf.front()->ornament == Ornament::Door ? panelled : glazed);
                    }
                    for (const KitPiece& piece : *shown) {
                        if (!piece.door && !glassOfDoor(piece) && piece.floor == 0 && piece.ornament == Ornament::None &&
                            piece.kind != PieceKind::Neon && piece.kind != PieceKind::Sign &&
                            piece.minimum.x < right - 0.01F && piece.maximum.x > left + 0.01F &&
                            piece.minimum.z < z1 + 0.5F && piece.maximum.z > z0 - 0.9F &&
                            piece.minimum.y < drawn.slabThickness + 2.1F &&
                            piece.maximum.y > drawn.slabThickness + 0.1F) {
                            ADD_FAILURE() << how << ": a piece of kind " << static_cast<int>(piece.kind)
                                          << " in the doorway, x " << piece.minimum.x << ".." << piece.maximum.x
                                          << " z " << piece.minimum.z << ".." << piece.maximum.z << " y "
                                          << piece.minimum.y << ".." << piece.maximum.y;
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(styles.size(), 8U);
    EXPECT_GT(several, 10U);
    EXPECT_GT(glazed, 10U);
    EXPECT_GT(panelled, 10U);
}

// A shop window with a door in it is one pane from pillar to pillar and up to
// its head, the door's steel standing through it, so one room shows behind the
// door and beside it. Opened, the door's part of the pane stands whole.
// REQ-113
TEST(PlaceRules, AShopWindowAndItsDoorAreOnePane) {
    using mechapunk::PieceKind;
    mechapunk::KitParams params = mechapunk::DefaultsOf(LabStyle::Dorm);
    params.lotWidth = 28;
    params = mechapunk::Clamped(params);
    ASSERT_TRUE(mechapunk::RulesOf(params.style).shopfront);
    const float half = static_cast<float>(params.lotWidth) * 0.5F;
    const float spot = mechapunk::StreetSpotFor(params, half + 1.9F, mechapunk::kDoorHalf).x;
    params.streetDoors = {spot};
    const float x = spot - half;
    const auto pieces = mechapunk::GenerateBuilding(params);
    const auto panesAt = [x](const std::vector<KitPiece>& shown) {
        std::vector<KitPiece> panes;
        std::ranges::copy_if(shown, std::back_inserter(panes), [x](const KitPiece& piece) {
            return piece.kind == PieceKind::Glass && piece.floor == 0 && piece.minimum.x < x && x < piece.maximum.x &&
                   piece.minimum.z > 0.0F;
        });
        return panes;
    };
    const auto whole = panesAt(pieces);
    ASSERT_EQ(whole.size(), 1U);
    const float bay = static_cast<float>(params.lotWidth) /
                      std::round(static_cast<float>(params.lotWidth) / params.bayWidth);
    EXPECT_NEAR(whole[0].maximum.x - whole[0].minimum.x, bay - params.pierWidth, 0.01F);
    EXPECT_GT(whole[0].maximum.y, params.slabThickness + 2.3F) << "over the door";
    const auto open = panesAt(mechapunk::CutPieces(pieces, 0, params, mechapunk::KitMeshes{}));
    ASSERT_EQ(open.size(), 1U);
    EXPECT_NEAR(open[0].maximum.x - open[0].minimum.x, 2.0F * mechapunk::kDoorHalf, 0.01F);
    EXPECT_FLOAT_EQ(open[0].maximum.y, whole[0].maximum.y);
}

// Homes meet on the facade's bay lines, on both sides of a corridor or behind
// an open deck, and every way down goes through the core.
// REQ-098
TEST(PlaceRules, HomesStandOnTheBaysAndWaysOutTakeTheCore) {
    for (const LabStyle style : {LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced,
                                 LabStyle::Gallery}) {
        mechapunk::KitParams params = SmallestOf(style);
        params.lotWidth = 40;
        params.lotDepth = std::max(params.lotDepth, 16);
        params = mechapunk::Clamped(params);
        const char* name = mechapunk::RulesOf(style).name;
        const mechapunk::LabInterior interior = mechapunk::PlanInterior(params);
        ASSERT_GT(interior.floors.size(), 2U) << name;
        const mechapunk::LabFloorPlan& plan = interior.floors.at(1);
        EXPECT_EQ(plan.corridor, style != LabStyle::Gallery) << name;
        std::size_t front = 0;
        std::size_t back = 0;
        for (const mechapunk::LabUnit& unit : plan.units) {
            if (mechapunk::ClassOf(unit.kind) == sim::ApartmentClass::None) {
                continue;
            }
            (unit.windowsOnPlusZ ? front : back) += 1;
            for (const float x : {unit.rect.x0, unit.rect.x1}) {
                const bool onBay = std::ranges::any_of(plan.bayLines, [&](float line) {
                    return std::abs(line - x) < 0.31F;
                });
                EXPECT_TRUE(onBay) << name << ": a party wall at " << x;
            }
            const std::vector<mechapunk::NavPoint> way =
                mechapunk::WayOut(params, interior, 1, unit, std::nullopt);
            const float halfW = static_cast<float>(params.lotWidth) * 0.5F;
            const float halfD = static_cast<float>(params.lotDepth) * 0.5F;
            EXPECT_TRUE(std::ranges::any_of(way, [&](const mechapunk::NavPoint& point) {
                const float x = point.position.x + halfW;
                const float z = point.position.z + halfD;
                return point.floor == 1 && x >= plan.core.x0 && x <= plan.core.x1 &&
                       z >= plan.core.z0 && z <= plan.core.z1;
            })) << name << ": a way down that misses the core";
        }
        EXPECT_GT(back, 0U) << name;
        if (style != LabStyle::Gallery) {
            EXPECT_GT(front, 0U) << name << ": homes on one side only";
        }
    }
    // Offices of forty floors keep some for machines.
    mechapunk::KitParams tower = mechapunk::DefaultsOf(LabStyle::Skyscraper);
    tower.floors = 40;
    const mechapunk::LabInterior offices = mechapunk::PlanInterior(mechapunk::Clamped(tower));
    EXPECT_TRUE(std::ranges::any_of(offices.floors, [](const mechapunk::LabFloorPlan& plan) {
        return std::ranges::any_of(plan.units, [](const mechapunk::LabUnit& unit) {
            return unit.kind == mechapunk::LabSpace::Plant;
        });
    })) << "no floor of machines";
}

// A cinema's and a theater's rooms are bound to their halls, and a hall with
// no core on the ground floor is left straight to the street, never by stairs.
// REQ-154
TEST(PlaceRules, AVenueBuildingsHallsOpenOnTheStreet) {
    std::size_t halls = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 1000});
        for (const sim::Building& building : world.State().city.buildings) {
            if (building.kind != sim::BuildingKind::Venue) {
                continue;
            }
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
            const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, 0);
            ASSERT_NE(plan, nullptr) << building.name;
            const std::vector<mechapunk::RoomPlan> rooms =
                mechapunk::RoomsOfFloor(building, replan, 0);
            EXPECT_EQ(rooms.size(), building.rooms.size()) << building.name;
            for (const mechapunk::RoomPlan& room : rooms) {
                ASSERT_TRUE(room.unit.has_value()) << building.name;
                const mechapunk::LabSpace space = plan->units.at(*room.unit).kind;
                EXPECT_TRUE(space == mechapunk::LabSpace::Cinema ||
                            space == mechapunk::LabSpace::Auditorium)
                    << building.name << " " << mechapunk::LabSpaceName(space);
                const std::vector<mechapunk::NavPoint> way =
                    mechapunk::WayOutOf(replan, 0, room, 0);
                ASSERT_FALSE(way.empty()) << building.name;
                EXPECT_TRUE(way.back().outside);
                EXPECT_TRUE(std::ranges::all_of(way, [](const mechapunk::NavPoint& point) {
                    return point.floor == 0;
                }));
            }
            // An open hall with no core is left straight before its own
            // middle, wherever in it the robot stood.
            const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(0));
            const float halfW = static_cast<float>(read.params.lotWidth) * 0.5F;
            const float halfD = static_cast<float>(read.params.lotDepth) * 0.5F;
            for (const mechapunk::LabUnit& unit : plan->units) {
                if (unit.enclosure != mechapunk::LabEnclosure::Open || plan->core.Width() > 0.0F) {
                    continue;
                }
                const glm::vec3 stood{unit.rect.x0 + 2.0F - halfW, 0.0F,
                                      ((unit.rect.z0 + unit.rect.z1) * 0.5F) - halfD};
                const std::vector<mechapunk::NavPoint> way =
                    mechapunk::WayOut(read.params, read.interior, 0, unit, stood);
                ASSERT_FALSE(way.empty()) << building.name;
                EXPECT_TRUE(way.back().outside);
                // Or beside it, where a pillar of the front stands there.
                EXPECT_NEAR(way.back().position.x,
                            mechapunk::StreetSpotFor(read.params, (unit.rect.x0 + unit.rect.x1) * 0.5F,
                                                     mechapunk::kDoorHalf).x - halfW, 0.01F)
                    << building.name;
                ++halls;
            }
        }
    }
    EXPECT_GT(halls, 0U);
}

// The roof glass lies over its platform whichever way that faces, level and
// square to the streets, and moves with it.
// REQ-212
TEST(PlaceRules, TheStationRoofFollowsItsPlatform) {
    const auto paneOf = [](glm::vec3 middle, glm::vec3 along, glm::vec3 out) {
        return mechapunk::StationRoofPieces({.middle = middle, .along = along, .out = out}).boxes.front();
    };
    const glm::vec3 x{1.0F, 0.0F, 0.0F};
    const glm::vec3 z{0.0F, 0.0F, 1.0F};
    const mechapunk::MetroBox east = paneOf({0.0F, 2.0F, 0.0F}, x, z);
    EXPECT_LT(east.opacity, 1.0F);
    const mechapunk::MetroBox moved = paneOf({5.0F, 3.0F, -7.0F}, x, z);
    for (int axis = 0; axis < 3; ++axis) {
        const float by = glm::vec3{5.0F, 1.0F, -7.0F}[axis];
        EXPECT_NEAR(moved.minimum[axis] - east.minimum[axis], by, 1e-4F);
        EXPECT_NEAR(moved.maximum[axis] - east.maximum[axis], by, 1e-4F);
    }
    // Turned a quarter: its length and its width change places.
    const mechapunk::MetroBox north = paneOf({0.0F, 2.0F, 0.0F}, z, x);
    const glm::vec3 size = east.maximum - east.minimum;
    const glm::vec3 turned = north.maximum - north.minimum;
    EXPECT_GT(size.x, size.z);
    EXPECT_NEAR(turned.z, size.x, 1e-4F);
    EXPECT_NEAR(turned.x, size.z, 1e-4F);
    EXPECT_NEAR(turned.y, size.y, 1e-4F);
    // The other side of the track.
    const mechapunk::MetroBox across = paneOf({0.0F, 2.0F, 0.0F}, x, -z);
    EXPECT_NEAR(across.minimum.z, -east.maximum.z, 1e-4F);
}

// A robot in a gang is shown with the gang's colour, any other with none.
// REQ-016
TEST(PlaceRules, ARobotsFrameCarriesItsGangsColour) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 200}).State();
    ASSERT_FALSE(state.gangs.empty());
    for (std::size_t index = 0; index < state.gangs.size(); ++index) {
        state.gangs[index].color = 0x102030U + static_cast<std::uint32_t>(index);
    }
    for (std::size_t index = 0; index < state.robots.size(); ++index) {
        const std::size_t gang = index % (state.gangs.size() + 1);
        state.robots[index].gang =
            gang < state.gangs.size() ? state.gangs[gang].id : sim::EntityId{};
    }
    const std::vector<sim::Robot> robots = state.robots;
    const std::vector<sim::Gang> gangs = state.gangs;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    mechapunk::SimulationHost host(std::move(*world));
    const auto frame = host.LatestFrame();
    ASSERT_EQ(frame->robots.size(), robots.size());
    for (std::size_t index = 0; index < robots.size(); ++index) {
        const auto gang = std::ranges::find(gangs, robots[index].gang, &sim::Gang::id);
        EXPECT_EQ(frame->robots[index].gangColor, gang != gangs.end() ? gang->color : 0U)
            << robots[index].name;
    }
}

// Without its catalogue the robots' store is told why, by name, instead of
// failing; the box figure's models are gone.
// REQ-284
TEST(PlaceRules, AMissingRobotCatalogueSaysSo) {
    const auto missing = mechapunk::ReadRobotCatalogue("no/such/folder/catalogue.json");
    ASSERT_FALSE(missing.has_value());
    EXPECT_NE(missing.error().find("catalogue.json"), std::string::npos) << missing.error();
    EXPECT_FALSE(std::filesystem::exists(std::filesystem::path{MECHAPUNK_MODEL_DIR} / "robot"));
    for (const auto& file : std::filesystem::directory_iterator(
             std::filesystem::path{MECHAPUNK_ASSET_DIR} / "forma")) {
        EXPECT_FALSE(file.path().filename().string().starts_with("robot_")) << file.path();
    }
}
