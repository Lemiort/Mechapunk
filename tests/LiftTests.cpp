// The lifts as drawn: a shaft for every building whose cars run past its
// floors, and riders who go up and down with their car.
// REQ-349
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

#include "InteriorCut.hpp"
#include "LiftRide.hpp"
#include "LiftShafts.hpp"
#include "PlanWays.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::LiftShaft;

namespace {

bool Overlap(const mechapunk::LabRect& a, const mechapunk::LabRect& b) {
    constexpr float kTouch = 1e-3F;
    return a.x0 < b.x1 - kTouch && b.x0 < a.x1 - kTouch && a.z0 < b.z1 - kTouch && b.z0 < a.z1 - kTouch;
}

}  // namespace

TEST(Lifts, EveryDormitoryWithALiftHasItsShaft) {
    std::size_t dormitories = 0;
    for (const std::uint64_t seed : {1ULL, 2ULL}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 8000});
        for (const sim::Building& building : world.State().city.buildings) {
            const std::uint32_t cars = sim::CarsOf(building.floors, sim::ElevatorRules{});
            if (cars == 0) {
                continue;
            }
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {}, false);
            if (replan.reads.empty() || replan.reads.front().params.style != mechapunk::LabStyle::Dorm) {
                continue;
            }
            ++dormitories;
            for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
                const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
                EXPECT_FALSE(mechapunk::LiftShaftsOf(read.params, read.interior, floor).empty()) << building.name << " floor " << floor;
            }
        }
    }
    EXPECT_GT(dormitories, 10U);
}

// Shafts stand in their core, clear of each other and of the stair, and wide
// enough to walk into.
TEST(Lifts, ShaftsStandClearInTheirCore) {
    std::size_t shafts = 0;
    for (const std::uint64_t seed : {2ULL, 7ULL}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 3000});
        for (const sim::Building& building : world.State().city.buildings) {
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {}, false);
            for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
                const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, floor);
                if (plan == nullptr) {
                    continue;
                }
                const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
                const mechapunk::Stair stair = mechapunk::StairOf(read.params, read.interior);
                const std::vector<LiftShaft> all = mechapunk::LiftShaftsOf(read.params, read.interior, floor);
                for (std::size_t at = 0; at < all.size(); ++at) {
                    const LiftShaft& shaft = all[at];
                    ++shafts;
                    EXPECT_GE(shaft.rect.x0, stair.x0 + stair.run + 1.2F) << building.name;
                    EXPECT_LE(shaft.rect.x1, plan->core.x1) << building.name;
                    EXPECT_GE(shaft.rect.z0, plan->core.z0) << building.name;
                    EXPECT_LE(shaft.rect.z1, plan->core.z1) << building.name;
                    EXPECT_GE(shaft.gap, 0.4F) << building.name;
                    for (std::size_t other = at + 1; other < all.size(); ++other) {
                        EXPECT_FALSE(Overlap(shaft.rect, all[other].rect)) << building.name;
                    }
                }
            }
        }
    }
    EXPECT_GT(shafts, 200U);
}

// From stepping in until it gets out a rider is exactly as high as its car,
// and it boards only while the doors stand open.
TEST(Lifts, ARiderGoesWithItsCar) {
    const sim::ElevatorRules rules;
    std::size_t rides = 0;
    for (const std::uint32_t floors : {5U, 12U, 30U}) {
        sim::ElevatorBookings bookings;
        for (std::uint32_t from = 0; from < floors; from += 2) {
            for (std::uint32_t to = 0; to < floors; to += 3) {
                const double ready = 480.0 + (0.37 * static_cast<double>((from * floors) + to));
                const auto booked = bookings.Book(sim::EntityId{1}, floors, from, to, ready, rules);
                if (!booked) {
                    continue;
                }
                ++rides;
                const sim::RouteStep step{.kind = sim::StepKind::Elevator, .starts = ready, .ends = booked->arrivesAt,
                                          .building = sim::EntityId{1}, .fromFloor = from, .toFloor = to,
                                          .car = booked->car, .place = booked->place};
                // However late it comes, it walks to the doors before it is in them.
                if (sim::BoardingMinute(step, rules) > ready + 1e-6) {
                    EXPECT_GT(mechapunk::LiftRideAt(step, ready, rules).opens, ready);
                }
                double before = from;
                for (double minute = ready; minute <= step.ends; minute += 0.005) {
                    const mechapunk::LiftRide ride = mechapunk::LiftRideAt(step, minute, rules);
                    if (ride.in > 0.0F) {
                        EXPECT_NEAR(ride.floor, sim::CarFloorAt(floors, booked->car, minute, rules), 1e-3) << floors << ": " << from << " to " << to;
                    }
                    // One who comes as the doors close has to squeeze in.
                    if (ride.in > 0.0F && ride.in < 1.0F && ready < sim::BoardingMinute(step, rules) - 0.08) {
                        EXPECT_GT(mechapunk::LiftDoorsOpen(floors, booked->car, from, minute, rules), 0.0F);
                    }
                    EXPECT_LE(std::abs(ride.floor - before), 0.11);
                    before = ride.floor;
                }
                const mechapunk::LiftRide last = mechapunk::LiftRideAt(step, step.ends, rules);
                EXPECT_NEAR(last.floor, to, 1e-3);
                EXPECT_FLOAT_EQ(last.in, 1.0F);
            }
        }
    }
    EXPECT_GT(rides, 40U);
}
