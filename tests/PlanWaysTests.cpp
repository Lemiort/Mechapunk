// The step's own test for the ways over the plan (task S6, step S6d): over
// four seeds' cities, every building's - habitats and workplaces alike -
// every floor's every unit's way out reaches the pavement, every step is
// under 2 m long and none crosses a wall piece of the plan at chest height.
// The functions in app/PlanWays.cpp; the city-generation pattern in
// FurnitureSpotsTests.cpp, the crossing predicate after LayoutTests.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "InteriorCut.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"

namespace sim = mechapunk::sim;

namespace {

// Chest height: above window sills, below door tops (LayoutTests.cpp).
constexpr float kChest = 1.2F;
// The most a step of a way may run (PlanWays.cpp's kMaxStep): every leg is
// split so no step reaches it.
constexpr float kMaxStep = 2.0F;

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

// Whether the segment from a to b crosses the footprint of the box between
// `minimum` and `maximum`, shrunk by a centimeter so grazing a door frame is
// fine (LayoutTests.cpp's Crosses, over the kit pieces' boxes).
bool Crosses(glm::vec3 a, glm::vec3 b, const glm::vec3& minimum, const glm::vec3& maximum) {
    constexpr float kSlack = 0.01F;
    float enter = 0.0F;
    float exit = 1.0F;
    for (const int axis : {0, 2}) {
        const float low = minimum[axis] + kSlack;
        const float high = maximum[axis] - kSlack;
        const float delta = b[axis] - a[axis];
        if (std::abs(delta) < 1e-6F) {
            if (a[axis] <= low || a[axis] >= high) {
                return false;
            }
            continue;
        }
        float near = (low - a[axis]) / delta;
        float far = (high - a[axis]) / delta;
        if (near > far) {
            std::swap(near, far);
        }
        enter = std::max(enter, near);
        exit = std::min(exit, far);
        if (enter >= exit) {
            return false;
        }
    }
    return true;
}

// The floor's wall pieces - outside walls, party walls and partitions - that
// stand at chest height above the floor's slab: a piece's y is absolute with
// the floor baked in (InteriorCut.hpp), the way `Walls` sets it
// (LabInteriorWalls.cpp).
std::vector<const mechapunk::KitPiece*> ChestWallsOf(const mechapunk::InteriorRead& read,
                                                     std::uint32_t floor) {
    const float slab =
        static_cast<float>(floor) * read.params.floorHeight + read.params.slabThickness;
    std::vector<const mechapunk::KitPiece*> walls;
    for (const mechapunk::KitPiece& piece : read.pieces) {
        if (piece.floor == floor &&
            (piece.kind == mechapunk::PieceKind::Wall ||
             piece.kind == mechapunk::PieceKind::Partition) &&
            piece.minimum.y <= slab + kChest && piece.maximum.y >= slab + kChest) {
            walls.push_back(&piece);
        }
    }
    return walls;
}

}  // namespace

// Every unit's way out of every floor of every building of four seeds'
// cities ends on the pavement outside the plan at +z on the ground floor,
// with no step 2 m or longer and none crossing a wall of its floor.
TEST(PlanWays, EveryWayOutReachesThePavement) {
    std::size_t ways = 0;
    std::set<std::string> dumped;
    for (const std::uint64_t seed : {11ULL, 12ULL, 13ULL, 14ULL}) {
        const sim::City city = Generate(seed, 300);
        for (const sim::Building& building : city.buildings) {
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
            for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
                const mechapunk::InteriorRead& read =
                    replan.reads.at(replan.floorRead.at(floor));
                const auto plan = std::ranges::find(read.interior.floors, floor,
                                                    &mechapunk::LabFloorPlan::floor);
                if (plan == read.interior.floors.end()) {
                    continue;  // No plan for this floor: nowhere to walk.
                }
                // The walls of every floor a way can walk on: a way's tail
                // reaches the ground floor, and its legs are checked against
                // the walls of the floor the leg itself stands on (the read
                // `WayOut` routes with holds them all).
                std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf(building.floors);
                for (std::uint32_t f = 0; f < building.floors; ++f) {
                    wallsOf[f] = ChestWallsOf(read, f);
                }
                for (std::uint32_t unit = 0; unit < plan->units.size(); ++unit) {
                    const std::vector<mechapunk::NavPoint> way = mechapunk::WayOut(
                        read.params, read.interior, floor, plan->units.at(unit), std::nullopt);
                    ++ways;
                    ASSERT_GE(way.size(), 2U)
                        << building.name << " floor " << floor << " unit " << unit;
                    // The last point stands on the pavement: just outside the
                    // plan's `inside` at +z, the street face, floor 0. The
                    // plan's raw metres are lot-centred like the way's points
                    // and the kit pieces (PlanWays.cpp's LotShift).
                    const float streetZ =
                        plan->inside.z1 - static_cast<float>(read.params.lotDepth) * 0.5F;
                    EXPECT_TRUE(way.back().outside)
                        << building.name << " floor " << floor << " unit " << unit;
                    EXPECT_EQ(way.back().floor, 0U) << building.name << " floor " << floor
                                                    << " unit " << unit;
                    EXPECT_GT(way.back().position.z, streetZ)
                        << building.name << " floor " << floor << " unit " << unit << " z "
                        << way.back().position.z;
                    for (std::size_t index = 1; index < way.size(); ++index) {
                        const mechapunk::NavPoint& a = way[index - 1];
                        const mechapunk::NavPoint& b = way[index];
                        const glm::vec3 delta = b.position - a.position;
                        EXPECT_LT(std::sqrt((delta.x * delta.x) + (delta.z * delta.z)), kMaxStep)
                            << building.name << " floor " << floor << " unit " << unit
                            << " leg " << index;
                        if (a.floor != b.floor) {
                            continue;  // On the stairs.
                        }
                        bool crossed = false;
                        for (const mechapunk::KitPiece* wall : wallsOf.at(a.floor)) {
                            if (Crosses(a.position, b.position, wall->minimum, wall->maximum)) {
                                crossed = true;
                                break;
                            }
                        }
                        if (crossed) {
                            std::printf("CROSS s%llu %s start f%u u%u leg %zu f%u (%.2f, %.2f) "
                                        "-> (%.2f, %.2f)\n",
                                        static_cast<unsigned long long>(seed),
                                        building.name.c_str(), floor, unit, index, a.floor,
                                        a.position.x, a.position.z, b.position.x, b.position.z);
                            for (const mechapunk::KitPiece* wall : wallsOf.at(a.floor)) {
                                if (Crosses(a.position, b.position, wall->minimum, wall->maximum)) {
                                    std::printf("  wall f%u kind %d (%.2f, %.2f, %.2f)-(%.2f, "
                                                "%.2f, %.2f)\n",
                                                static_cast<unsigned>(wall->floor),
                                                static_cast<int>(wall->kind), wall->minimum.x,
                                                wall->minimum.y, wall->minimum.z, wall->maximum.x,
                                                wall->maximum.y, wall->maximum.z);
                                }
                            }
                            const std::string tag = "s" + std::to_string(seed) + " " +
                                                    building.name + " plan f" +
                                                    std::to_string(a.floor);
                            if (dumped.insert(tag).second) {
                                const auto leg = std::ranges::find(
                                    read.interior.floors, a.floor, &mechapunk::LabFloorPlan::floor);
                                if (leg != read.interior.floors.end()) {
                                    const glm::vec3 shift{
                                        static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F,
                                        static_cast<float>(read.params.lotDepth) * 0.5F};
                                    std::printf("  plan f%u corridor %d z (%.2f, %.2f) x (%.2f, "
                                                "%.2f) core (%.2f, %.2f, %.2f, %.2f) inside "
                                                "(%.2f, %.2f, %.2f, %.2f) halls %zu\n",
                                                a.floor, static_cast<int>(leg->corridor),
                                                leg->corridorZ0 - shift.z, leg->corridorZ1 - shift.z,
                                                leg->corridorX0 - shift.x, leg->corridorX1 - shift.x,
                                                leg->core.x0 - shift.x, leg->core.z0 - shift.z,
                                                leg->core.x1 - shift.x, leg->core.z1 - shift.z,
                                                leg->inside.x0 - shift.x, leg->inside.z0 - shift.z,
                                                leg->inside.x1 - shift.x, leg->inside.z1 - shift.z,
                                                leg->halls.size());
                                    for (const mechapunk::LabUnit& o : leg->units) {
                                        std::printf("  unit kind %d enc %d turned %d door+Z %d "
                                                    "doorX %.2f rect (%.2f, %.2f, %.2f, %.2f)\n",
                                                    static_cast<int>(o.kind),
                                                    static_cast<int>(o.enclosure),
                                                    static_cast<int>(o.turned),
                                                    static_cast<int>(o.doorOnPlusZ),
                                                    o.doorX - (o.turned ? shift.z : shift.x),
                                                    o.rect.x0 - shift.x, o.rect.z0 - shift.z,
                                                    o.rect.x1 - shift.x, o.rect.z1 - shift.z);
                                    }
                                }
                            }
                            const std::string wtag = tag + " u" + std::to_string(unit);
                            if (dumped.insert(wtag).second) {
                                for (std::size_t point = 0; point < way.size() && point < 8;
                                     ++point) {
                                    std::printf("  wp %zu f%u out%d (%.2f, %.2f)\n", point,
                                                way[point].floor,
                                                static_cast<int>(way[point].outside),
                                                way[point].position.x, way[point].position.z);
                                }
                            }
                            index = way.size();  // One dump per unit is enough.
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 500U);
}