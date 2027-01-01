// Skipping to a robot's next event: the city stops in the minute of the event
// and goes on as the player had it.
// REQ-351
#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include "PublishPolicy.hpp"
#include "SimulationHost.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"

namespace sim = mechapunk::sim;
using mechapunk::PublishPolicy;
using mechapunk::SimulationHost;
using mechapunk::WorldFrame;

namespace {

sim::World SmallCity() { return sim::World::Generate({.seed = 5, .robots = 200}); }

// Draws pictures until the skip is over and its minute shown.
std::shared_ptr<const WorldFrame> DrawSkip(SimulationHost& host) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (std::chrono::steady_clock::now() < deadline) {
        static_cast<void>(host.LatestFrame());
        if (!host.IsSkipping()) {
            return host.LatestFrame();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return nullptr;
}

// The minute of the robot's next event, by a city of its own run minute by minute.
sim::Tick NextEvent(sim::World& world, sim::EntityId id) {
    bool news = false;
    world.SetEventSink([&](const sim::SimEvent& event) {
        news = news || (event.robot == id && event.kind != sim::EventKind::Talked && event.kind != sim::EventKind::RentPaid);
    });
    const sim::Robot before = *world.FindRobot(id);
    while (true) {
        world.Step();
        const sim::Robot* now = world.FindRobot(id);
        if (news || now == nullptr || now->activity != before.activity || now->location != before.location ||
            now->destination != before.destination) {
            return world.CurrentTick();
        }
    }
}

}  // namespace

// From a pause and at the highest speed alike: never a minute late.
TEST(Skip, StopsInTheMinuteOfTheEvent) {
    sim::World plain = SmallCity();
    const sim::EntityId robot = plain.State().robots.at(7).id;
    SimulationHost host(SmallCity());
    host.SetPaused(true);
    for (int event = 0; event != 12; ++event) {
        const sim::Tick expected = NextEvent(plain, robot);
        host.SkipToNextEvent(robot);
        EXPECT_TRUE(host.IsSkipping());
        const auto frame = DrawSkip(host);
        ASSERT_NE(frame, nullptr) << "the skip did not end";
        ASSERT_EQ(frame->tick, expected) << "event " << event;
        EXPECT_TRUE(host.IsPaused());
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_EQ(host.LatestFrame()->tick, plain.CurrentTick()) << "a paused city stays where the skip left it";
}

TEST(Skip, ARunningCityRunsOnAtItsSpeed) {
    SimulationHost host(SmallCity());
    host.SetSpeed(6000.0);  // A hundred minutes a second.
    const sim::EntityId robot = host.LatestFrame()->robots.at(7).id;
    host.SkipToNextEvent(robot);
    const auto frame = DrawSkip(host);
    ASSERT_NE(frame, nullptr);
    EXPECT_FALSE(host.IsPaused());
    EXPECT_EQ(host.Speed(), 6000.0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (host.LatestFrame()->tick < frame->tick + 5 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    EXPECT_GE(host.LatestFrame()->tick, frame->tick + 5);
}

TEST(Skip, ThePlayerCanStopIt) {
    SimulationHost host(SmallCity());
    host.SetPaused(true);
    const sim::EntityId robot = host.LatestFrame()->robots.at(7).id;
    host.SkipToNextEvent(robot);
    host.CancelSkip();
    EXPECT_FALSE(host.IsSkipping());
    EXPECT_TRUE(host.IsPaused());
    // A word on the pause ends it too, and is obeyed.
    host.SkipToNextEvent(robot);
    host.SetPaused(false);
    EXPECT_FALSE(host.IsSkipping());
    EXPECT_FALSE(host.IsPaused());
    host.SkipToNextEvent({});
    EXPECT_FALSE(host.IsSkipping()) << "no robot, no skip";
}

// Saving waits for no event.
TEST(Skip, ASaveEndsIt) {
    SimulationHost host(SmallCity());
    host.SetPaused(true);
    host.SkipToNextEvent(host.LatestFrame()->robots.at(7).id);
    static_cast<void>(host.LatestFrame());
    const auto path = std::filesystem::temp_directory_path() / "mechapunk-skip.json";
    EXPECT_TRUE(host.Save(path).has_value());
    EXPECT_FALSE(host.IsSkipping());
    EXPECT_TRUE(host.IsPaused());
    std::filesystem::remove(path);
}

// A robot that is no more has no next event.
TEST(Skip, EndsForARobotThatIsGone) {
    SimulationHost host(SmallCity());
    host.SetPaused(true);
    const sim::Tick start = host.LatestFrame()->tick;
    host.SkipToNextEvent(sim::EntityId{987654321});
    const auto frame = DrawSkip(host);
    ASSERT_NE(frame, nullptr);
    EXPECT_LE(frame->tick, start + 2);
}

TEST(PublishPolicy, ASkipHoldsTheWorkerAndStartsOnce) {
    PublishPolicy policy;
    policy.SkipRequested();
    EXPECT_TRUE(policy.HoldWorker());
    EXPECT_TRUE(policy.FlushDue());
    policy.Flushed();
    EXPECT_TRUE(policy.StartSkip());
    EXPECT_FALSE(policy.StartSkip()) << "a second chain of steps would overshoot";
    EXPECT_TRUE(policy.HoldWorker()) << "only single steps";
    EXPECT_FALSE(policy.MinutePassed());
    EXPECT_FALSE(policy.CatchUpDue(true)) << "the next minute is near";
    policy.EndSkip();
    EXPECT_TRUE(policy.FlushDue()) << "the minute of the event is shown";
    policy.Flushed();
    EXPECT_FALSE(policy.HoldWorker());
}
