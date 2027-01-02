// Where robots wait for a lift: places apart and off the way out of the doors,
// kept while others come and go, and walks to them and from them without a
// jump.
// REQ-362
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>

#include "InteriorCut.hpp"
#include "LiftQueue.hpp"
#include "LiftRide.hpp"
#include "LiftShafts.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::LiftQueue;

namespace {

constexpr float kApart = 0.4F;
constexpr float kWalk = 80.0F;  // Metres a minute.

std::vector<glm::vec3> Row(int places) {
    std::vector<glm::vec3> row;
    for (int at = 0; at < places; ++at) {
        row.emplace_back(0.8F + (0.5F * static_cast<float>(at)), 0.0F, 0.0F);
    }
    return row;
}

}  // namespace

TEST(LiftQueue, EachHasAPlaceAndKeepsItWhileOthersComeAndGo) {
    LiftQueue queue;
    const sim::EntityId building{7};
    const auto take = [&](std::uint64_t robot, std::uint32_t car = 0) {
        return queue.Take(building, 2, car, robot, {}, kApart, [] { return Row(3); });
    };
    const glm::vec3 first = take(1);
    const glm::vec3 second = take(2);
    const glm::vec3 third = take(3);
    EXPECT_GE(glm::distance(first, second), kApart);
    EXPECT_GE(glm::distance(second, third), kApart);
    // The hall is full: one more shares a place, and only then.
    EXPECT_NE(take(4), glm::vec3{});
    queue.NewFrame();
    EXPECT_EQ(take(2), second);
    EXPECT_EQ(take(3), third);
    queue.NewFrame();
    EXPECT_EQ(take(3), third);
    queue.NewFrame();
    // Those who no longer ask have left theirs: the nearest is free again.
    EXPECT_EQ(take(5), first);
    EXPECT_EQ(take(3), third);
    // Over to the other car's doors: its old place is free.
    EXPECT_EQ(take(5, 1), first);
}

TEST(LiftQueue, WithoutAPlaceOneWaitsAtTheDoors) {
    LiftQueue queue;
    const glm::vec3 door{3.0F, 0.0F, 1.0F};
    EXPECT_EQ(queue.Take(sim::EntityId{1}, 0, 0, 1, door, kApart, [] { return std::vector<glm::vec3>{}; }), door);
}

TEST(LiftQueue, ARobotWalksToItsPlaceAndFromItIntoTheCar) {
    const glm::vec3 door{};
    const glm::vec3 place{3.0F, 0.0F, 1.0F};
    const glm::vec3 inside{0.0F, 0.0F, -1.5F};
    constexpr double kSettled = 10.0;
    constexpr double kOpens = 10.5;
    constexpr double kBoards = 10.58;
    constexpr double kStep = 0.001;
    const auto at = [&](double now) {
        return now < kOpens ? mechapunk::WaitingAt(door, place, kSettled, now, kWalk).position
                            : mechapunk::SteppingIn(door, place, inside, kSettled, kOpens, kBoards, now, kWalk).position;
    };
    glm::vec3 before = at(kSettled);
    EXPECT_EQ(before, door);
    for (double now = kSettled + kStep; now <= kBoards + kStep; now += kStep) {
        EXPECT_LE(glm::distance(at(now), before), kWalk * static_cast<float>(kStep) * 1.01F) << now;
        before = at(now);
    }
    EXPECT_EQ(at(kOpens - 0.01), place);
    EXPECT_LT(glm::distance(before, inside), 1e-3F);
}

// Places beside every dormitory's doors: off the way out of them, clear of the
// walls, and apart.
TEST(LiftQueue, ThePlacesBeforeRealDoorsAreClearAndApart) {
    std::size_t doors = 0;
    std::size_t roomy = 0;
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 6000});
    for (const sim::Building& building : world.State().city.buildings) {
        const std::uint32_t cars = sim::CarsOf(building.floors, sim::ElevatorRules{});
        if (cars == 0) {
            continue;
        }
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        const std::uint32_t floor = 1;
        const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
        const std::vector<mechapunk::LiftShaft> shafts = mechapunk::LiftShaftsOf(read.params, read.interior, floor);
        if (shafts.empty()) {
            continue;
        }
        const glm::vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
        const std::vector<glm::vec3> places = mechapunk::LiftWaitPlaces(read, floor, 0);
        ++doors;
        roomy += places.size() >= 6 ? 1U : 0U;
        for (std::size_t one = 0; one < places.size(); ++one) {
            const glm::vec3 raw = places[one] + half;
            for (const mechapunk::LiftShaft& shaft : shafts) {
                const float out = (raw.z - shaft.DoorWall()) * shaft.toward;
                EXPECT_FALSE(std::abs(raw.x - shaft.Middle()) < shaft.gap && out > 0.0F && out < 1.5F) << building.name;
            }
            for (const mechapunk::KitPiece& piece : read.pieces) {
                if (piece.floor == floor && (piece.kind == mechapunk::PieceKind::Wall || piece.kind == mechapunk::PieceKind::Partition)) {
                    EXPECT_FALSE(places[one].x > piece.minimum.x && places[one].x < piece.maximum.x && places[one].z > piece.minimum.z &&
                                 places[one].z < piece.maximum.z)
                        << building.name;
                }
            }
            for (std::size_t other = 0; other < one; ++other) {
                EXPECT_GE(glm::distance(places[one], places[other]), kApart) << building.name;
            }
        }
    }
    EXPECT_GT(doors, 20U);
    EXPECT_GE(roomy * 10U, doors * 9U) << roomy << " of " << doors;
}

// A morning in two cities: no two who wait stand closer than in a full room
// while the hall has room, and nobody jumps. REQ-362
TEST(LiftQueue, NoTwoShareAPlaceOverAMorning) {
    std::size_t waiting = 0;
    std::size_t close = 0;
    std::size_t full = 0;
    for (const std::uint64_t seed : {1ULL, 2ULL}) {
        sim::World world = sim::World::Generate({.seed = seed, .robots = 6000});
        std::map<std::uint64_t, mechapunk::InteriorReplan> replans;
        LiftQueue queue;
        world.RunFor(6 * 60);
        for (int minute = 0; minute < 3 * 60; ++minute) {
            world.Step();
            const auto tick = static_cast<double>(world.State().tick);
            for (const double now : {tick + 0.25, tick + 0.75}) {
                queue.NewFrame();
                std::map<std::pair<std::uint64_t, std::uint32_t>, std::vector<std::pair<glm::vec3, std::size_t>>> halls;
                for (const sim::Robot& robot : world.State().robots) {
                    const sim::RouteStep* step = sim::StepAt(robot.route, now);
                    if (step == nullptr || step->kind != sim::StepKind::Elevator) {
                        continue;
                    }
                    const double settled = mechapunk::LiftApproachOf(*step, sim::ElevatorRules{}).settled;
                    if (now < settled || now >= mechapunk::LiftRideAt(*step, now, {}).opens) {
                        continue;
                    }
                    const sim::Building& building = *std::ranges::find(world.State().city.buildings, step->building, &sim::Building::id);
                    auto [found, added] = replans.try_emplace(building.id.value);
                    if (added) {
                        found->second = mechapunk::ReplanInterior(building, {});
                    }
                    const mechapunk::InteriorRead& read = found->second.reads.at(found->second.floorRead.at(step->fromFloor));
                    const auto places = mechapunk::LiftWaitPlaces(read, step->fromFloor, step->car);
                    if (places.empty()) {
                        continue;
                    }
                    const glm::vec3 door{};
                    const glm::vec3 place = queue.Take(building.id, step->fromFloor, step->car, robot.id.value, door, kApart,
                                                       [&] { return places; });
                    halls[{building.id.value, step->fromFloor}].emplace_back(place, places.size());
                }
                for (const auto& [where, here] : halls) {
                    waiting += here.size();
                    for (std::size_t one = 0; one < here.size(); ++one) {
                        if (here.size() * 2U > here[one].second) {
                            ++full;  // Past what the hall holds apart.
                            continue;
                        }
                        for (std::size_t other = 0; other < one; ++other) {
                            close += glm::distance(here[one].first, here[other].first) < 0.38F ? 1U : 0U;
                        }
                    }
                }
            }
        }
    }
    EXPECT_EQ(close, 0U);
    EXPECT_GT(waiting, 500U);
    EXPECT_LT(full * 20U, waiting) << full << " of " << waiting;
}

// A morning's riders followed through their waits and into their cars in
// small steps: nobody moves faster than it walks, save one the car left no
// time, who steps in as it did before it had a place.
TEST(LiftQueue, NobodyHurriesIntoItsCar) {
    std::size_t rides = 0;
    std::size_t hurried = 0;
    float fastest = 0.0F;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 6000});
    std::map<std::uint64_t, mechapunk::InteriorReplan> replans;
    std::map<std::pair<std::uint64_t, double>, sim::RouteStep> seen;
    world.RunFor(6 * 60);
    for (int minute = 0; minute < 3 * 60; ++minute) {
        world.Step();
        for (const sim::Robot& robot : world.State().robots) {
            for (const sim::RouteStep& step : robot.route) {
                if (step.kind == sim::StepKind::Elevator && step.boards > 0.0) {
                    seen.insert_or_assign({robot.id.value, step.starts}, step);
                }
            }
        }
    }
    for (const auto& [who, step] : seen) {
        const sim::Building& building = *std::ranges::find(world.State().city.buildings, step.building, &sim::Building::id);
        auto [found, added] = replans.try_emplace(building.id.value);
        if (added) {
            found->second = mechapunk::ReplanInterior(building, {});
        }
        const mechapunk::InteriorRead& read = found->second.reads.at(found->second.floorRead.at(step.fromFloor));
        const auto places = mechapunk::LiftWaitPlaces(read, step.fromFloor, step.car);
        const std::vector<mechapunk::LiftShaft> shafts = mechapunk::LiftShaftsOf(read.params, read.interior, step.fromFloor);
        if (places.empty() || shafts.empty()) {
            continue;
        }
        const glm::vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
        const glm::vec3 door = shafts.at(std::min<std::size_t>(step.car, shafts.size() - 1U)).Door() - half;
        // The farthest of its places is the hardest.
        const glm::vec3 place = places.back();
        const double settled = mechapunk::LiftApproachOf(step, sim::ElevatorRules{}).settled;
        const double opens = mechapunk::LiftRideAt(step, settled, {}).opens;
        if (opens <= settled) {
            continue;  // The car left it no time to stand anywhere.
        }
        ++rides;
        constexpr double kStep = 0.001;
        glm::vec3 before = mechapunk::WaitingAt(door, place, settled, settled, kWalk).position;
        float most = 0.0F;
        for (double now = settled + kStep; now <= step.boards + kStep; now += kStep) {
            const glm::vec3 at = now < opens
                                     ? mechapunk::WaitingAt(door, place, settled, now, kWalk).position
                                     : mechapunk::SteppingIn(door, place, door + glm::vec3{0.0F, 0.0F, -1.5F}, settled, opens,
                                                             step.boards, now, kWalk)
                                           .position;
            most = std::max(most, glm::distance(at, before) / static_cast<float>(kStep));
            before = at;
        }
        fastest = std::max(fastest, most);
        hurried += most > kWalk * 1.05F ? 1U : 0U;
    }
    EXPECT_GT(rides, 200U);
    EXPECT_EQ(hurried, 0U) << hurried << " of " << rides << ", fastest " << fastest << " m a minute";
}

