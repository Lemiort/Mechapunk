// The lifts as drawn: a shaft for every building whose cars run past its
// floors, and riders who go up and down with their car.
// REQ-349
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "InteriorCut.hpp"
#include "LiftRide.hpp"
#include "LiftShafts.hpp"
#include "PlanWays.hpp"
#include "RouteWalks.hpp"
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

// From its room a rider walks as far as the core's hall and straight to the
// doors, through no wall and not by way of the stairs.
// REQ-354
TEST(Lifts, ARiderLeavesTheHallForTheLift) {
    std::size_t ways = 0;
    std::size_t shorter = 0;
    for (const std::uint64_t seed : {2ULL, 7ULL}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 3000});
        for (const sim::Building& building : world.State().city.buildings) {
            if (sim::CarsOf(building.floors, sim::ElevatorRules{}) == 0) {
                continue;
            }
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {}, false);
            const std::uint32_t floor = building.floors - 1;
            const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, floor);
            if (plan == nullptr) {
                continue;
            }
            const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
            const std::vector<LiftShaft> shafts = mechapunk::LiftShaftsOf(read.params, read.interior, floor);
            const auto core = mechapunk::CorePoint(read.params, read.interior, floor);
            if (shafts.empty() || !core) {
                continue;
            }
            const glm::vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
            const mechapunk::WalkPoint hall{.position = (core->position - half) * mechapunk::CityView::kUnitsPerMeter, .spread = 0.0F, .building = {}, .floor = floor};
            const auto walls = mechapunk::ChestWallsOf(read, floor);
            for (const auto& unit : plan->units) {
                std::vector<mechapunk::WalkPoint> way;
                for (const mechapunk::NavPoint& point : mechapunk::WayOut(read.params, read.interior, floor, unit, std::nullopt)) {
                    way.push_back({.position = point.position * mechapunk::CityView::kUnitsPerMeter, .spread = 0.0F, .building = {}, .floor = point.floor});
                }
                const std::size_t left = mechapunk::route_detail::LiftHallOf(way, floor, hall);
                ASSERT_LT(left, way.size()) << building.name;
                ++ways;
                shorter += left < mechapunk::route_detail::LandingOf(way, floor) ? 1U : 0U;
                EXPECT_LT(glm::distance(way[left].position, hall.position), 0.7F * mechapunk::CityView::kUnitsPerMeter) << building.name;
                for (const LiftShaft& shaft : shafts) {
                    std::vector<glm::vec3> path{(way[left].position / mechapunk::CityView::kUnitsPerMeter) + half};
                    if (const auto aside = shaft.Aside()) {
                        path.push_back(*aside);
                    }
                    path.push_back(shaft.Door());
                    for (std::size_t at = 1; at < path.size(); ++at) {
                        for (const mechapunk::KitPiece* wall : walls) {
                            EXPECT_FALSE(mechapunk::Crosses(path[at - 1] - half, path[at] - half, wall->minimum, wall->maximum)) << building.name;
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 100U);
    EXPECT_GT(shorter, ways / 2);
}

// REQ-368
TEST(Lifts, OneWaitsUntilTheDoorsOpenOrTheTrainComes) {
    const mechapunk::LiftMotion lifts;
    sim::RouteStep lift{.kind = sim::StepKind::Elevator, .starts = 7.0, .ends = 12.0, .fromFloor = 0, .toFloor = 3};
    EXPECT_GT(mechapunk::WaitsUntil(lift, 8.0, lifts), 1000.0) << "no car is known yet";
    lift.boards = 10.0;
    const double opens = mechapunk::WaitsUntil(lift, 8.0, lifts);
    EXPECT_GT(opens, 9.0);
    EXPECT_LE(opens, 10.0);
    EXPECT_EQ(mechapunk::WaitsUntil(lift, 11.0, lifts), 0.0) << "it rides";
    const sim::RouteStep platform{.kind = sim::StepKind::Wait, .starts = 7.0, .ends = 9.0};
    EXPECT_EQ(mechapunk::WaitsUntil(platform, 8.0, lifts), 9.0);
    const sim::RouteStep street{.kind = sim::StepKind::Street, .starts = 7.0, .ends = 9.0};
    EXPECT_EQ(mechapunk::WaitsUntil(street, 8.0, lifts), 0.0);
}

// It is at the doors before it steps in, at the pace it set out with, and has
// not moved on before.
// REQ-355
TEST(Lifts, ARobotReachesTheDoorsBeforeItStepsIn) {
    const sim::ElevatorRules rules;
    const mechapunk::LiftMotion lifts;
    for (const std::uint32_t from : {0U, 5U}) {
        sim::RouteStep step{.kind = sim::StepKind::Elevator, .starts = 7.3, .ends = 9.0, .fromFloor = from, .toFloor = 3};
        const double there = step.starts + sim::ReachMinutes(step, rules);
        for (double boards = there; boards < there + 1.0; boards += 0.03) {
            step.boards = boards;
            const mechapunk::LiftRide ride = mechapunk::LiftRideAt(step, step.starts, lifts);
            EXPECT_GE(ride.opens, there - 1e-9);
            EXPECT_LE(ride.opens, boards);
            EXPECT_EQ(ride.in, 0.0F);
        }
    }
}

// Which car comes is known from the whole minute it calls in: it crosses over
// to the second one's doors between then and stepping in.
// REQ-355
TEST(Lifts, ARobotCrossesToTheCarThatCame) {
    const sim::ElevatorRules rules;
    for (double starts = 7.0; starts < 8.0; starts += 0.07) {
        sim::RouteStep step{.kind = sim::StepKind::Elevator, .starts = starts, .ends = 12.0, .toFloor = 3, .car = 1};
        const mechapunk::LiftApproach waiting = mechapunk::LiftApproachOf(step, rules);
        EXPECT_EQ(waiting.told, std::floor(waiting.there));
        EXPECT_GE(waiting.settled, waiting.there);
        EXPECT_GE(waiting.settled, waiting.told + 0.1 - 1e-9);
        // That the car came in a later minute changes nothing before it.
        step.boards = waiting.told + 1.01;
        EXPECT_GE(mechapunk::LiftApproachOf(step, rules).settled, waiting.there);
        step.boards = waiting.there + 0.1;
        const double settled = mechapunk::LiftApproachOf(step, rules).settled;
        EXPECT_GE(settled, waiting.there);
        EXPECT_GE(settled - waiting.told, 0.05 - 1e-9);
        EXPECT_GE(mechapunk::LiftRideAt(step, starts, {}).opens, settled);
        EXPECT_LT(mechapunk::LiftRideAt(step, starts, {}).opens, step.boards);
    }
}

// A city just loaded shows its cars where they were, with their doors.
// REQ-355
TEST(Lifts, ALoadedCityShowsItsCarsOnTheirWay) {
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000});
    world.RunFor((19 * 60) + 7);
    const auto loaded = sim::World::FromState(world.State());
    ASSERT_TRUE(loaded) << loaded.error();
    const mechapunk::LiftMotion lifts{.cars = loaded->State().lifts};
    const auto now = static_cast<double>(loaded->State().tick);
    std::size_t boarding = 0;
    for (const sim::Robot& robot : loaded->State().robots) {
        for (const sim::RouteStep& step : robot.route) {
            if (step.kind == sim::StepKind::Elevator && step.boards > now + 0.1 && step.boards < now + 1.0) {
                ++boarding;
                EXPECT_GT(lifts.DoorsOpen(step.building, step.car, step.fromFloor, step.boards - 0.02), 0.5F);
                EXPECT_NEAR(lifts.FloorAt(step.building, step.car, step.boards - 0.02), step.fromFloor, 1e-6);
            }
        }
    }
    EXPECT_GT(boarding, 0U);
}

// From stepping in until it gets out a rider is exactly as high as its car,
// and it boards only while the doors stand open.
// REQ-355
TEST(Lifts, ARiderGoesWithItsCar) {
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000});
    world.RunFor(6 * 60);
    std::size_t rides = 0;
    for (int minute = 0; minute < 6 * 60; ++minute) {
        world.Step();
        const auto now = static_cast<double>(world.State().tick);
        const mechapunk::LiftMotion lifts{.cars = world.State().lifts};
        for (const sim::Robot& robot : world.State().robots) {
            for (const sim::RouteStep& step : robot.route) {
                if (step.kind != sim::StepKind::Elevator || step.starts >= now + 1.0 || step.ends <= now) {
                    continue;
                }
                rides += step.boards > 0.0 ? 1U : 0U;
                double before = -1.0;
                for (double at = std::max(now, step.starts); at < std::min(now + 1.0, step.ends); at += 0.005) {
                    const mechapunk::LiftRide ride = mechapunk::LiftRideAt(step, at, lifts);
                    if (ride.in > 0.0F) {
                        EXPECT_NEAR(ride.floor, lifts.FloorAt(step.building, step.car, at), 1e-3);
                    }
                    if (ride.in > 0.0F && ride.in < 1.0F && step.boards - step.starts > 0.09) {
                        EXPECT_GT(lifts.DoorsOpen(step.building, step.car, step.fromFloor, at), 0.0F);
                    }
                    if (before >= 0.0) {
                        EXPECT_LE(std::abs(ride.floor - before), 0.11);
                    }
                    before = ride.floor;
                }
                if (step.boards > 0.0 && step.ends < now + 1.0) {
                    EXPECT_NEAR(mechapunk::LiftRideAt(step, step.ends, lifts).floor, step.toFloor, 1e-3);
                }
            }
        }
    }
    EXPECT_GT(rides, 40U);
}
