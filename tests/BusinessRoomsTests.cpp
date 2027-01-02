// REQ-333: every business has a room of its own, and nobody else's way leads
// through it.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "FloorRooms.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "RoomSpots.hpp"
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

std::vector<RobotFrame> FramesOf(const sim::World& world) {
    std::vector<RobotFrame> robots;
    for (const sim::Robot& robot : world.State().robots) {
        RobotFrame frame;
        frame.id = robot.id;
        frame.activity = robot.activity;
        frame.location = robot.location;
        frame.destination = robot.destination;
        frame.workspace = robot.workspace;
        robots.push_back(frame);
    }
    return robots;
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
                    // Guests stand at the shelves, each in a place of its own. REQ-347
                    EXPECT_GT(plan.sought, 0U) << building.name << " floor " << floor;
                    for (std::size_t at = 0; at < plan.sought; ++at) {
                        const glm::vec3 before = plan.spots.at(at).position;
                        EXPECT_TRUE(std::ranges::any_of(places, [&](const PlacedCarton& box) {
                            return std::hypot(box.position.x - before.x, box.position.z - before.z) < 0.9F;
                        })) << building.name << " floor " << floor;
                    }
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

// REQ-338
TEST(BusinessRooms, ArcadesWardsClinicsAndChargingBaysAreFurnishedForTheirTrade) {
    constexpr std::array kTrades{std::pair{sim::RoomKind::Arcade, Ornament::ArcadeCabinet}, std::pair{sim::RoomKind::RepairWard, Ornament::HospitalBed},
                                 std::pair{sim::RoomKind::Clinic, Ornament::HospitalBed}, std::pair{sim::RoomKind::ChargingBay, Ornament::Charger}};
    std::array<int, kTrades.size()> seen{};
    for (std::uint64_t seed = 1; seed <= 3; ++seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 4000});
        for (const sim::Building& building : world.State().city.buildings) {
            const auto trade = [&](const sim::Room& room) { return std::ranges::find(kTrades, room.kind, [](const auto& each) { return each.first; }); };
            if (std::ranges::none_of(building.rooms, [&](const sim::Room& room) { return trade(room) != kTrades.end(); })) {
                continue;
            }
            const InteriorReplan replan = ReplanInterior(building, {});
            for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
                for (const RoomPlan& plan : RoomsOfFloor(building, replan, floor)) {
                    const sim::Room& room = *std::ranges::find(building.rooms, plan.room, &sim::Room::id);
                    const auto wanted = trade(room);
                    if (wanted == kTrades.end()) {
                        continue;
                    }
                    const auto count = [&](Ornament ornament) {
                        return std::ranges::count_if(replan.reads.at(replan.floorRead.at(floor)).pieces, [&](const KitPiece& piece) {
                            return piece.floor == floor && piece.ornament == ornament && piece.minimum.x >= plan.minimum.x && piece.maximum.x <= plan.maximum.x &&
                                   piece.minimum.z >= plan.minimum.z && piece.maximum.z <= plan.maximum.z;
                        });
                    };
                    EXPECT_GT(count(wanted->second), 0) << building.name << ": " << room.name;
                    // Shelves only where the clinic's parts go.
                    EXPECT_LE(count(Ornament::ShopShelf), room.kind == sim::RoomKind::Clinic ? 3 : 0) << building.name << ": " << room.name;
                    EXPECT_GT(plan.staffSpots, 0U) << building.name << ": " << room.name;
                    // A busy one is as full as its floor lets it be.
                    EXPECT_GE(plan.spots.size(), std::min(room.capacity, 40U)) << building.name << ": " << room.name;
                    ++seen.at(static_cast<std::size_t>(wanted - kTrades.begin()));
                }
            }
        }
    }
    // A clinic for every 2,500 robots is enough.
    for (std::size_t at = 0; at < seen.size(); ++at) {
        EXPECT_GT(seen[at], kTrades[at].first == sim::RoomKind::Clinic ? 1 : 10);
    }
}

// REQ-338
TEST(BusinessRooms, TheShopsOfAMallReachBackToItsDeliveryStrip) {
    for (const int depth : {42, 49, 58, 66, 73}) {
        KitParams params = DefaultsOf(LabStyle::Mall);
        params.lotWidth = depth * 3 / 2;
        params.lotDepth = depth;
        params = Clamped(params);
        // The back row of its screens sits under the ceiling.
        for (const KitPiece& piece : GenerateBuilding(params)) {
            if (piece.ornament == Ornament::SeatRow) {
                EXPECT_LT(piece.maximum.y, (static_cast<float>(piece.floor + 1) * params.floorHeight)) << "depth " << params.lotDepth;
            }
        }
        for (const LabFloorPlan& plan : PlanInterior(params).floors) {
            float all = 0.0F;
            float stores = 0.0F;
            float strips = 0.0F;
            for (const LabUnit& unit : plan.units) {
                const float area = unit.rect.Width() * unit.rect.Depth();
                all += area;
                stores += unit.kind == LabSpace::Stock ? area : 0.0F;
                strips = std::max(strips, unit.kind == LabSpace::Stock && unit.enclosure == LabEnclosure::Open ? std::min(unit.rect.Width(), unit.rect.Depth()) : 0.0F);
            }
            EXPECT_LT(stores, all * 0.25F) << "depth " << params.lotDepth << " floor " << plan.floor;
            EXPECT_LE(strips, 19.0F) << "depth " << params.lotDepth << " floor " << plan.floor;
        }
    }
}

// REQ-336 REQ-356: a stock room belongs to the shop before it and is entered
// from it; what is nobody's has no shelves.
TEST(BusinessRooms, AMallsStockRoomsOpenIntoTheirShops) {
    const KitParams params = Clamped(DefaultsOf(LabStyle::Mall));
    const LabInterior interior = PlanInterior(params);
    std::vector<KitPiece> pieces;
    BuildInterior(params, interior, pieces);
    int stores = 0;
    for (const LabFloorPlan& plan : interior.floors) {
        const float ground = static_cast<float>(plan.floor) * params.floorHeight;
        for (const LabUnit& unit : plan.units) {
            if (unit.kind != LabSpace::Stock) {
                continue;
            }
            const auto shelves = std::ranges::count_if(pieces, [&](const KitPiece& each) {
                return each.ornament == Ornament::ShopShelf && each.floor == plan.floor && each.minimum.x > unit.rect.x0 && each.minimum.x < unit.rect.x1 &&
                       each.minimum.z > unit.rect.z0 && each.minimum.z < unit.rect.z1;
            });
            if (!unit.storeOf) {
                EXPECT_EQ(shelves, 0);
                continue;
            }
            ++stores;
            EXPECT_GT(shelves, 0);
            EXPECT_LT(static_cast<float>(shelves), unit.rect.Width() / 1.8F);
            const LabUnit& shop = plan.units.at(*unit.storeOf);
            ASSERT_TRUE(shop.backDoorX);
            EXPECT_EQ(*shop.backDoorX, unit.doorX);
            EXPECT_TRUE(unit.doorX > shop.rect.x0 && unit.doorX < shop.rect.x1);
            const float z = unit.doorOnPlusZ ? unit.rect.z1 : unit.rect.z0;
            for (const KitPiece& each : pieces) {
                const bool door = each.ornament == Ornament::Door || each.ornament == Ornament::DoorFrame;
                const bool high = each.minimum.y > ground + 2.1F || each.maximum.y < ground + 0.5F;
                EXPECT_TRUE(door || high || each.floor != plan.floor || each.minimum.x > unit.doorX + 0.3F || each.maximum.x < unit.doorX - 0.3F ||
                            each.minimum.z > z + 0.6F || each.maximum.z < z - 0.6F)
                    << "in the way at " << unit.doorX << ", " << z << ": " << each.minimum.x << " to " << each.maximum.x;
            }
        }
    }
    EXPECT_GT(stores, 2);
}

// REQ-358
TEST(BusinessRooms, NobodyStandsInAnother) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 3000});
    struct Floor {
        std::vector<RoomPlan> rooms;
        RoomSpots spots;
    };
    std::vector<Floor> floors;
    for (const sim::Building& building : world.State().city.buildings) {
        const InteriorReplan replan = ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            std::vector<RoomPlan> rooms = RoomsOfFloor(building, replan, floor);
            std::erase_if(rooms, [](const RoomPlan& room) { return room.home || room.spots.empty(); });
            if (!rooms.empty()) {
                floors.push_back({.rooms = std::move(rooms), .spots = {}});
            }
        }
    }
    std::size_t met = 0;
    for (int hour = 0; hour < 24; ++hour) {
        world.RunFor(60);
        const std::vector<RobotFrame> robots = FramesOf(world);
        for (Floor& floor : floors) {
            std::vector<const RoomPlan*> seen;
            for (const RoomPlan& room : floor.rooms) {
                seen.push_back(&room);
            }
            floor.spots = AssignRoomSpots(RobotsNear(robots, seen, floor.spots), seen, {}, floor.spots);
            for (const RoomPlan& room : floor.rooms) {
                std::vector<glm::vec3> places;
                for (const auto& [robot, taken] : floor.spots.taken) {
                    if (taken.room == room.room) {
                        places.push_back(room.spots.at(taken.spot).position);
                    }
                }
                met += places.size();
                for (std::size_t a = 0; a < places.size(); ++a) {
                    for (std::size_t b = a + 1; b < places.size(); ++b) {
                        EXPECT_GT(std::hypot(places[a].x - places[b].x, places[a].z - places[b].z), 0.37F)
                            << "room " << room.room.value << " at " << hour;
                    }
                }
            }
        }
    }
    EXPECT_GT(met, 2000U);
}

// Over a day nobody lies down at work: not in a ward, and not a clinic's staff
// past the places behind its counter.
// REQ-361
TEST(BusinessRooms, NoWorkerLiesDown) {
    std::size_t atWork = 0;
    std::size_t lying = 0;
    for (const std::uint64_t seed : {1U, 2U}) {
        sim::World world = sim::World::Generate({.seed = seed, .robots = 6000});
        std::vector<std::pair<std::vector<RoomPlan>, RoomSpots>> floors;
        for (const sim::Building& building : world.State().city.buildings) {
            const InteriorReplan replan = ReplanInterior(building, {});
            for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
                std::vector<RoomPlan> rooms = RoomsOfFloor(building, replan, floor);
                std::erase_if(rooms, [](const RoomPlan& room) { return room.home || room.spots.empty(); });
                if (!rooms.empty()) {
                    floors.emplace_back(std::move(rooms), RoomSpots{});
                }
            }
        }
        for (int hour = 0; hour < 24; ++hour) {
            world.RunFor(60);
            const std::vector<RobotFrame> robots = FramesOf(world);
            for (auto& [rooms, spots] : floors) {
                std::vector<const RoomPlan*> seen;
                for (const RoomPlan& room : rooms) {
                    seen.push_back(&room);
                }
                spots = AssignRoomSpots(RobotsNear(robots, seen, spots), seen, {}, spots);
                for (const auto& [id, taken] : spots.taken) {
                    const auto robot = std::ranges::find(robots, id, [](const RobotFrame& each) { return each.id.value; });
                    const auto room = std::ranges::find(rooms, taken.room, &RoomPlan::room);
                    if (robot->workspace != taken.room) {
                        continue;
                    }
                    ++atWork;
                    lying += room->spots.at(taken.spot).pose == Pose::Lying ? 1U : 0U;
                }
            }
        }
    }
    EXPECT_EQ(lying, 0U);
    EXPECT_GT(atWork, 2000U);
}
