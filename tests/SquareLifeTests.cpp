// REQ-311
// Life on the central square: free, better in company, worse in rain, and no
// business.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Weather.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << (world ? "" : world.error());
    return std::move(*world);
}

const sim::Room& SquareOf(const sim::World& world) {
    const sim::City& city = world.State().city;
    return city.FindBuilding(city.centre->square)->rooms.front();
}

// A city on its second day at 15:00, the weather held as given.
sim::WorldState Afternoon(std::uint64_t seed, std::uint32_t robots, std::uint32_t rain) {
    sim::World world = sim::World::Generate({.seed = seed, .robots = robots});
    world.RunFor(sim::kMinutesPerDay + (15 * sim::kMinutesPerHour));
    sim::WorldState state = world.State();
    state.weather.rain = rain;
    state.weather.changesAt = state.tick + (30 * sim::kMinutesPerDay);
    return state;
}

std::uint32_t VisitsInADay(std::uint64_t seed, std::uint32_t rain) {
    sim::World world = Load(Afternoon(seed, 600, rain));
    std::uint32_t visits = 0;
    const sim::EntityId square = SquareOf(world).id;
    world.SetEventSink([&](const sim::SimEvent& event) {
        visits += event.kind == sim::EventKind::ArrivedAtVenue && event.room == square ? 1U : 0U;
    });
    world.RunFor(sim::kMinutesPerDay);
    return visits;
}

}  // namespace

// Those with nothing have the square, and it is never fuller than it holds.
TEST(SquareLife, LonelyRobotsWithoutCreditsMeetThere) {
    sim::WorldState state = Afternoon(3, 600, 0);
    for (sim::Robot& robot : state.robots) {
        robot.savings = 0;
        sim::SetCredits(state, robot, 0);
        robot.needs.social = 100;
        robot.needs.charge = std::max(robot.needs.charge, 900);
        robot.needs.condition = std::max(robot.needs.condition, 900);
    }
    sim::World world = Load(std::move(state));
    const sim::EntityId square = SquareOf(world).id;
    std::uint32_t arrived = 0;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::ArrivedAtVenue && event.room == square) {
            EXPECT_EQ(event.credits, 0);
            ++arrived;
        }
    });
    std::uint32_t most = 0;
    std::uint32_t stays = 0;
    // How lonely each came, and when.
    std::map<std::uint64_t, std::pair<std::int32_t, int>> cameWith;
    // Those there from before may leave the next minute.
    std::set<std::uint64_t> before;
    for (const sim::Robot& robot : world.State().robots) {
        if (robot.location == square) {
            before.insert(robot.id.value);
        }
    }
    for (int minute = 0; minute < 6 * 60; ++minute) {
        world.Step();
        most = std::max(most, world.GuestsIn(square));
        for (const sim::Robot& robot : world.State().robots) {
            if (before.contains(robot.id.value)) {
                continue;
            }
            const bool there = robot.activity == sim::RobotActivity::Visiting && robot.location == square;
            const auto came = cameWith.find(robot.id.value);
            if (there && came == cameWith.end()) {
                cameWith[robot.id.value] = {robot.needs.social, minute};
            } else if (!there && came != cameWith.end()) {
                // Less lonely than before, unless its shift called it away at once.
                if (minute - came->second.second >= 30) {
                    EXPECT_GT(robot.needs.social, came->second.first) << robot.name;
                    ++stays;
                }
                cameWith.erase(came);
            }
        }
    }
    EXPECT_GT(arrived, 20U);
    EXPECT_GT(stays, 10U);
    EXPECT_LE(most, sim::kSquarePlaces);
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// While it is full nobody sets off for it; when places come free, they do.
TEST(SquareLife, AFullSquareIsPassedOver) {
    sim::WorldState state = Afternoon(3, 1000, 0);
    const sim::EntityId square = state.city.FindBuilding(state.city.centre->square)->rooms.front().id;
    std::uint32_t there = 0;
    for (sim::Robot& robot : state.robots) {
        there += robot.location == square || robot.destination == square ? 1U : 0U;
    }
    const sim::Tick until = state.tick + 45;
    for (sim::Robot& robot : state.robots) {
        if (robot.location == square && robot.activity == sim::RobotActivity::Visiting) {
            robot.nextActionAt = until;
        } else if (robot.activity == sim::RobotActivity::Resting) {
            if (there < sim::kSquarePlaces && robot.shiftStartsAt > until + 60) {
                robot.activity = sim::RobotActivity::Visiting;
                robot.location = square;
                robot.nextActionAt = until;
                ++there;
                continue;
            }
            robot.savings = 0;
            sim::SetCredits(state, robot, 0);
            robot.needs.social = 100;
            robot.needs.charge = std::max(robot.needs.charge, 900);
            robot.needs.condition = std::max(robot.needs.condition, 900);
        }
    }
    ASSERT_EQ(there, sim::kSquarePlaces);
    sim::World world = Load(std::move(state));
    const auto setOff = [&] {
        std::set<std::uint64_t> robots;
        for (const sim::Robot& robot : world.State().robots) {
            if (robot.activity == sim::RobotActivity::Walking && robot.destination == square) {
                robots.insert(robot.id.value);
            }
        }
        return robots;
    };
    const auto holding = [&] {
        std::set<std::uint64_t> robots = setOff();
        for (const sim::Robot& robot : world.State().robots) {
            if (robot.activity == sim::RobotActivity::Visiting && robot.location == square) {
                robots.insert(robot.id.value);
            }
        }
        return robots;
    };
    std::size_t whileFull = 0;
    while (world.State().tick + 1 < until) {
        const std::set<std::uint64_t> before = holding();
        world.Step();
        const std::set<std::uint64_t> after = holding();
        EXPECT_LE(after.size(), sim::kSquarePlaces);
        // Nobody left that minute, so there was no place to go to.
        if (before.size() == sim::kSquarePlaces && std::ranges::includes(after, before)) {
            ++whileFull;
            EXPECT_EQ(after, before);
        }
    }
    EXPECT_GT(whileFull, 20U);
    world.RunFor(20);
    EXPECT_FALSE(setOff().empty());
}

// SC-007
TEST(SquareLife, RainKeepsAtLeastHalfAway) {
    std::uint32_t dry = 0;
    std::uint32_t wet = 0;
    std::uint32_t drizzle = 0;
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        dry += VisitsInADay(seed, 0);
        wet += VisitsInADay(seed, static_cast<std::uint32_t>(sim::kMaxRain));
        drizzle += VisitsInADay(seed, 25);  // As light as rain gets.
    }
    EXPECT_GT(dry, 100U);
    EXPECT_LE(drizzle * 2, dry);
    EXPECT_LE(wet * 2, dry);
}

TEST(SquareLife, VisitorsWalkAwayWhenRainBegins) {
    sim::WorldState state = Afternoon(5, 1500, 0);
    sim::World dry = Load(std::move(state));
    const sim::EntityId square = SquareOf(dry).id;
    for (int minute = 0; minute < 300 && dry.GuestsIn(square) < 10; ++minute) {
        dry.Step();
    }
    ASSERT_GE(dry.GuestsIn(square), 10U);
    state = dry.State();
    // Now the weather may change, until it is rain.
    state.weather.changesAt = state.tick + 1;
    sim::World world = Load(std::move(state));
    std::set<std::uint64_t> there;
    for (int minute = 0; minute < 600 && world.State().weather.rain == 0; ++minute) {
        there.clear();
        for (const sim::Robot& robot : world.State().robots) {
            if (robot.activity == sim::RobotActivity::Visiting && robot.location == square) {
                there.insert(robot.id.value);
            }
        }
        world.Step();
    }
    ASSERT_GT(world.State().weather.rain, 0U);
    ASSERT_FALSE(there.empty());
    std::set<std::uint64_t> left;
    // Some go the very minute it begins.
    for (const std::uint64_t id : there) {
        const sim::Robot& robot = *world.FindRobot(sim::EntityId{id});
        if (robot.location == square && robot.activity == sim::RobotActivity::Walking) {
            left.insert(id);
        }
    }
    for (int minute = 0; minute < 10; ++minute) {
        world.Step();
        for (const std::uint64_t id : there) {
            const sim::Robot& robot = *world.FindRobot(sim::EntityId{id});
            if (robot.location == square && robot.activity == sim::RobotActivity::Walking) {
                left.insert(id);
            } else if (robot.location != square) {
                EXPECT_TRUE(left.contains(id)) << robot.name << " was gone without a step";
            }
        }
    }
    EXPECT_EQ(left.size(), there.size());
}

TEST(SquareLife, ItIsNoBusiness) {
    EXPECT_FALSE(sim::IsVenue(sim::RoomKind::Square));
    EXPECT_TRUE(sim::CanVisit(sim::RoomKind::Square));
    EXPECT_FALSE(std::ranges::contains(sim::VenueKinds(), sim::RoomKind::Square));
    EXPECT_EQ(sim::FindStaffRules(sim::RoomKind::Square), nullptr);
    sim::World world = sim::World::Generate({.seed = 9, .robots = 300});
    const sim::Room before = SquareOf(world);
    EXPECT_EQ(sim::JobsAt(before), 0U);
    world.RunFor(8 * sim::kMinutesPerDay);
    const sim::Room& after = SquareOf(world);
    EXPECT_EQ(after.id, before.id);
    EXPECT_EQ(after.kind, sim::RoomKind::Square);
    EXPECT_EQ(after.owner, before.owner);
    EXPECT_EQ(after.pricePercent, before.pricePercent);
    EXPECT_EQ(world.FindOrganization(after.owner)->sector, sim::Sector::Government);
    EXPECT_FALSE(std::ranges::contains(world.State().robots, after.id, &sim::Robot::workspace));
}
