// REQ-304
// City Hall inside: the tall entrance hall with its grand stair, offices up both
// towers, the mayor's office, and the council chamber and the ceremony hall on top.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "BuildingKit.hpp"
#include "LabInterior.hpp"
#include "PlanWays.hpp"
#include "RouteWalks.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

using mechapunk::KitParams;
using mechapunk::KitPiece;
using mechapunk::LabEnclosure;
using mechapunk::LabFloorPlan;
using mechapunk::LabInterior;
using mechapunk::LabSpace;
using mechapunk::LabStyle;
using mechapunk::LabUnit;
using mechapunk::NavPoint;

namespace {

KitParams Params() { return mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::CityHall)); }

struct Found {
    std::uint32_t floor{};
    LabUnit unit;
};
std::vector<Found> AllOf(const LabInterior& interior, LabSpace kind) {
    std::vector<Found> found;
    for (const LabFloorPlan& plan : interior.floors) {
        for (const LabUnit& unit : plan.units) {
            if (unit.kind == kind) {
                found.push_back({plan.floor, unit});
            }
        }
    }
    return found;
}

}  // namespace

TEST(CityHallInterior, TheEntranceIsOneHallFourFloorsHighBetweenTheCounters) {
    const KitParams p = Params();
    const LabInterior interior = mechapunk::PlanInterior(p);
    const auto entrance = AllOf(interior, LabSpace::PublicHall);
    ASSERT_EQ(entrance.size(), 1U);
    EXPECT_EQ(entrance[0].floor, 0U);
    EXPECT_GT(entrance[0].unit.height, 3.5F * p.floorHeight);
    // No unit of the floors it reaches through stands in it.
    for (const LabFloorPlan& plan : interior.floors) {
        if (plan.floor == 0 || plan.floor >= mechapunk::kCityHallEntranceFloors) {
            continue;
        }
        for (const LabUnit& unit : plan.units) {
            const auto& hall = mechapunk::kCityHallEntrance;
            EXPECT_FALSE(unit.rect.x0 < hall.x1 - 0.1F && unit.rect.x1 > hall.x0 + 0.1F && unit.rect.z0 < hall.z1 - 0.1F &&
                         unit.rect.z1 > hall.z0 + 0.1F)
                << plan.floor << " " << mechapunk::LabSpaceName(unit.kind);
        }
    }
    const auto counters = AllOf(interior, LabSpace::Counters);
    ASSERT_EQ(counters.size(), 2U);
    EXPECT_LE(counters[0].unit.rect.x1, entrance[0].unit.rect.x0);
    EXPECT_GE(counters[1].unit.rect.x0, entrance[0].unit.rect.x1);
}

TEST(CityHallInterior, OfficesFillTheTowersUpToTheHallsOnTop) {
    const KitParams p = Params();
    const LabInterior interior = mechapunk::PlanInterior(p);
    for (std::uint32_t floor = 1; floor < mechapunk::kCityHallHallFloor; ++floor) {
        const auto plan = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
        ASSERT_NE(plan, interior.floors.end()) << floor;
        EXPECT_GT(plan->core.Width(), 1.0F) << floor;
        float area = 0.0F;
        for (const LabUnit& unit : plan->units) {
            area += unit.kind == LabSpace::Office ? unit.rect.Width() * unit.rect.Depth() : 0.0F;
        }
        EXPECT_GT(area, 2.0F * 30.0F * 50.0F) << floor;  // Both wings at least.
    }
    const auto council = AllOf(interior, LabSpace::CouncilChamber);
    const auto ceremony = AllOf(interior, LabSpace::CeremonyHall);
    ASSERT_EQ(council.size(), 1U);
    ASSERT_EQ(ceremony.size(), 1U);
    EXPECT_LT(council[0].unit.rect.x1, ceremony[0].unit.rect.x0);
    for (const Found& hall : {council[0], ceremony[0]}) {
        EXPECT_EQ(hall.floor, mechapunk::kCityHallHallFloor);
        EXPECT_GT(hall.unit.height, 3.0F * p.floorHeight);
        EXPECT_GT(hall.unit.rect.Width() * hall.unit.rect.Depth(), 1500.0F);
        // A door in its wall, onto the foyer between them.
        EXPECT_EQ(std::ranges::count(hall.unit.walls, true, &mechapunk::LabWall::lintel), 1);
    }
    EXPECT_EQ(AllOf(interior, LabSpace::MayorOffice).size(), 1U);
}

TEST(CityHallInterior, EveryWayFromUpstairsWalksDownTheGrandStair) {
    const KitParams p = Params();
    const LabInterior interior = mechapunk::PlanInterior(p);
    const auto& flight = mechapunk::kGrandStair.flight;
    const float halfW = static_cast<float>(p.lotWidth) * 0.5F;
    const float halfD = static_cast<float>(p.lotDepth) * 0.5F;
    // How high over the ground a point of a way stands.
    const auto height = [&](const NavPoint& point) {
        return (static_cast<float>(point.floor) * p.floorHeight) + point.position.y;
    };
    for (const std::uint32_t floor : {1U, 2U, 12U}) {
        const std::vector<NavPoint> way = mechapunk::WayFromCore(p, interior, floor);
        ASSERT_FALSE(way.empty());
        EXPECT_TRUE(way.back().outside);
        std::size_t climbing = 0;
        for (const NavPoint& point : way) {
            const float x = point.position.x + halfW;
            const float z = point.position.z + halfD;
            if (point.floor > 1 || x < flight.x0 || x > flight.x1 || z < flight.z0 || z > flight.z1) {
                continue;
            }
            ++climbing;
            // On the steps, not through them.
            const float expected = p.floorHeight * (flight.z1 - z) / flight.Depth();
            EXPECT_NEAR(height(point), expected, 0.2F) << floor << " at z " << z;
        }
        EXPECT_GE(climbing, 4U) << floor;
    }
    // Those who stay below or take the lift go past it.
    std::vector<NavPoint> past = mechapunk::PastTheStair(p);
    ASSERT_EQ(past.size(), 2U);
    for (const NavPoint& point : mechapunk::WayFromCore(p, interior, 0)) {
        const float x = point.position.x + halfW;
        const float z = point.position.z + halfD;
        EXPECT_FALSE(x > flight.x0 && x < flight.x1 && z > flight.z0 && z < flight.z1) << x << " " << z;
    }
    EXPECT_GT(past[0].position.x, flight.x1);
    EXPECT_TRUE(mechapunk::PastTheStair(mechapunk::DefaultsOf(LabStyle::Slab)).empty());
}

TEST(CityHallInterior, NothingStandsInTheWaysToTheStreet) {
    const KitParams p = Params();
    const LabInterior interior = mechapunk::PlanInterior(p);
    const auto pieces = mechapunk::GenerateBuilding(p);
    constexpr float kBody = 0.3F;
    for (const std::uint32_t floor : {0U, 1U}) {
        const std::vector<NavPoint> way = mechapunk::WayFromCore(p, interior, floor);
        for (std::size_t index = 1; index < way.size(); ++index) {
            const NavPoint& from = way[index - 1];
            const NavPoint& to = way[index];
            for (int part = 0; part <= 20; ++part) {
                const glm::vec3 at = from.position + ((to.position - from.position) * (static_cast<float>(part) / 20.0F));
                for (const KitPiece& piece : pieces) {
                    if (piece.kind != mechapunk::PieceKind::Furniture || piece.ornament != mechapunk::Ornament::Bench ||
                        piece.floor != from.floor || at.y > 0.5F) {
                        continue;
                    }
                    EXPECT_FALSE(at.x > piece.minimum.x - kBody && at.x < piece.maximum.x + kBody && at.z > piece.minimum.z - kBody &&
                                 at.z < piece.maximum.z + kBody)
                        << "floor " << floor << " at " << at.x << ", " << at.z;
                }
            }
        }
    }
}

TEST(CityHallInterior, TheGrandStairMeetsBothFloorsAndClearsTheLifts) {
    const KitParams p = Params();
    const LabInterior interior = mechapunk::PlanInterior(p);
    std::vector<KitPiece> pieces;
    mechapunk::BuildGrandStair(p, pieces);
    ASSERT_FALSE(pieces.empty());
    const auto level = [&](std::uint32_t floor) { return (static_cast<float>(floor) * p.floorHeight) + p.slabThickness; };
    const auto topAt = [&](float x, float z) {
        float top = 0.0F;
        for (const KitPiece& piece : pieces) {
            const bool tread = piece.paint == mechapunk::Paint::PanelLight;
            if (tread && x > piece.minimum.x && x < piece.maximum.x && z > piece.minimum.z && z < piece.maximum.z) {
                top = std::max(top, piece.maximum.y);
            }
        }
        return top;
    };
    const auto& stair = mechapunk::kGrandStair;
    EXPECT_NEAR(topAt(45.0F, 36.0F), level(1), 0.01F);
    EXPECT_NEAR(topAt(45.0F, stair.flight.z1 - 0.1F), level(0) + (p.floorHeight / 18.0F), 0.01F);
    EXPECT_NEAR(topAt(mechapunk::kCityHallEntrance.x0 + 0.5F, 36.0F), level(2), 0.01F);
    EXPECT_NEAR(topAt(mechapunk::kCityHallEntrance.x1 - 0.5F, 36.0F), level(2), 0.01F);
    for (const LabFloorPlan& plan : interior.floors) {
        EXPECT_LT(plan.core.z1, stair.landing.z0 - 2.0F) << plan.floor;
    }
}

// On City Hall's ground floor a lift rider goes round the grand stair, by
// the points nearest the car first on the way out and last on the way in.
TEST(CityHallInterior, ALiftRiderGoesRoundTheGrandStair) {
    namespace sim = mechapunk::sim;
    namespace route = mechapunk::route_detail;
    using mechapunk::WalkPoint;
    const auto at = [](float x, float z, std::uint32_t floor) {
        return WalkPoint{.position = {x, static_cast<float>(floor), z}, .spread = 0.0F, .building = sim::EntityId{7}, .floor = floor};
    };
    // From the core to the street, as PastTheStair gives them.
    const std::vector<WalkPoint> past{at(6.0F, 3.0F, 0), at(6.0F, 9.0F, 0)};
    const std::vector<WalkPoint> street{at(0.0F, 12.0F, 0), at(0.0F, 14.0F, 0)};
    const std::vector<WalkPoint> streetIn{street[1], street[0]};
    const mechapunk::RobotFrame frame{.id = sim::EntityId{1}, .destination = sim::EntityId{9}};
    const sim::City city;
    const auto orderOf = [&](const std::vector<WalkPoint>& walk, const glm::vec3& position) {
        const auto found = std::ranges::find_if(walk, [&](const WalkPoint& point) { return glm::distance(point.position, position) < 1e-3F; });
        EXPECT_NE(found, walk.end()) << position.x << ", " << position.z;
        return found - walk.begin();
    };
    for (const bool up : {true, false}) {
        const std::uint32_t from = up ? 0U : 6U;
        const std::uint32_t to = up ? 6U : 0U;
        const std::vector<route::ElevatorWalk> elevators{{.valid = true,
                                                          .doorFrom = at(1.0F, 0.0F, from),
                                                          .insideFrom = at(1.0F, -2.0F, from),
                                                          .insideTo = at(1.0F, -2.0F, to),
                                                          .doorTo = at(1.0F, 0.0F, to),
                                                          .past = past}};
        const std::vector<sim::RouteStep> steps{{.kind = sim::StepKind::Elevator, .starts = 0.0, .ends = 2.0,
                                                 .building = sim::EntityId{7}, .fromFloor = from, .toFloor = to}};
        const route::RouteWalks walks{.outWay = street, .inWay = street, .streets = {}, .car = std::nullopt, .elevators = elevators};
        const std::vector<WalkPoint> ride = route::StepPoints(city, steps, frame, walks, 0U);
        const auto door = orderOf(ride, at(1.0F, 0.0F, 0).position);
        const auto near = orderOf(ride, past[0].position);
        const auto far = orderOf(ride, past[1].position);
        const auto pavement = orderOf(ride, street[1].position);
        if (up) {
            EXPECT_TRUE(pavement < far && far < near && near < door);
        } else {
            EXPECT_TRUE(door < near && near < far && far < pavement);
        }
    }
}

// REQ-356
TEST(CityHallInterior, CustomsKeepsItsGoodsInAWalledRoomOfItsOwn) {
    const KitParams p = Params();
    const LabInterior interior = mechapunk::PlanInterior(p);
    const LabFloorPlan& ground = interior.floors.front();
    ASSERT_EQ(ground.floor, 0U);
    const auto store = std::ranges::find(ground.units, LabSpace::Stock, &LabUnit::kind);
    ASSERT_NE(store, ground.units.end());
    EXPECT_EQ(std::ranges::count(ground.units, LabSpace::Stock, &LabUnit::kind), 1);
    const auto counters = std::ranges::find(ground.units, LabSpace::Counters, &LabUnit::kind);
    ASSERT_TRUE(store->storeOf);
    EXPECT_EQ(*store->storeOf, counters - ground.units.begin()) << "the first counters are customs'";
    EXPECT_EQ(std::ranges::count(store->walls, true, &mechapunk::LabWall::lintel), 1) << "one door";

    const auto pieces = mechapunk::GenerateBuilding(p);
    const float halfW = static_cast<float>(p.lotWidth) * 0.5F;
    const float halfD = static_cast<float>(p.lotDepth) * 0.5F;
    int shelves = 0;
    int others = 0;
    for (const KitPiece& piece : pieces) {
        if (piece.ornament != mechapunk::Ornament::ShopShelf || piece.floor != 0) {
            continue;
        }
        const auto& r = store->rect;
        const bool inside = piece.minimum.x + halfW > r.x0 && piece.maximum.x + halfW < r.x1 && piece.minimum.z + halfD > r.z0 && piece.maximum.z + halfD < r.z1;
        ++(inside ? shelves : others);
    }
    EXPECT_GT(shelves, 100);
    EXPECT_EQ(others, 0);

    // Nobody's way to the street or the lifts leads through it.
    for (const std::uint32_t floor : {0U, 1U}) {
        for (const NavPoint& point : mechapunk::WayFromCore(p, interior, floor)) {
            EXPECT_FALSE(point.floor == 0 && point.position.x + halfW < store->rect.x1 && point.position.z + halfD < store->rect.z1);
        }
    }
}
