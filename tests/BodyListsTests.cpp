// The rows and sentences of the robot page's body section (task L, step L15),
// from frames made out of a generated city (guide 9.4).
#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>

#include "BodyLists.hpp"
#include "SimulationHost.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::BodyRows;
using mechapunk::BodySentences;
using mechapunk::RobotFrame;

namespace {
// The frame of the first robot of a generated city, with its body edited.
RobotFrame FrameOf(const sim::SimSettings& settings, const std::function<void(RobotFrame&)>& edit = {}) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 20, .settings = settings});
    const sim::Robot& robot = world.State().robots.front();
    RobotFrame frame{.id = robot.id, .wear = robot.wear, .body = robot.body, .held = robot.held};
    if (edit) {
        edit(frame);
    }
    return frame;
}

bool Says(const std::vector<std::string>& sentences, const std::string& text) {
    return std::ranges::any_of(sentences, [&](const std::string& said) {
        return said.find(text) != std::string::npos;
    });
}
}  // namespace

// REQ-066
TEST(BodyLists, FiveRowsHeadFirstWithTheHeldItemsInTheHands) {
    const sim::SimSettings settings;
    RobotFrame frame = FrameOf(settings, [](RobotFrame& robot) {
        robot.body.dominantHand = sim::BodyPart::RightHand;
        robot.held = {sim::HeldItem::Shopping, sim::HeldItem::Baton};
        sim::Part(robot.body, sim::BodyPart::Legs).condition = 250;
    });
    const auto rows = BodyRows(frame);
    ASSERT_EQ(rows.size(), 5U);
    EXPECT_EQ(rows[0].part, "head");
    EXPECT_EQ(rows[4].part, "legs");
    EXPECT_EQ(rows[4].condition, 250);
    EXPECT_EQ(rows[3].held, "shopping");  // The dominant hand, the right.
    EXPECT_EQ(rows[2].held, "a baton");
    EXPECT_TRUE(rows[0].held.empty());
    // A lost hand holds nothing: the second item has nowhere to go.
    sim::Part(frame.body, sim::BodyPart::LeftHand).lost = true;
    EXPECT_TRUE(BodyRows(frame)[2].held.empty());
}

TEST(BodyLists, TheSentencesSayWhatTheBodyMeans) {
    const sim::SimSettings settings;
    const RobotFrame whole = FrameOf(settings, [](RobotFrame& robot) {
        robot.body = sim::Body{};
        robot.wear = 0;
    });
    EXPECT_TRUE(BodySentences(whole, settings.body).empty());

    const RobotFrame worn = FrameOf(settings, [](RobotFrame& robot) {
        sim::Part(robot.body, sim::BodyPart::Legs).condition = 300;
        sim::Part(robot.body, sim::BodyPart::LeftHand).lost = true;
        sim::Part(robot.body, sim::BodyPart::LeftHand).condition = 0;
        sim::Part(robot.body, sim::BodyPart::Head).condition = 100;
        sim::Part(robot.body, sim::BodyPart::Torso).condition = 100;
        robot.held = {sim::HeldItem::Parcel};
        robot.wear = 800;
    });
    const auto said = BodySentences(worn, settings.body);
    EXPECT_TRUE(Says(said, "walks 2.0 times slower")) << said.size();
    EXPECT_TRUE(Says(said, "one working hand"));
    EXPECT_TRUE(Says(said, "no hand free"));
    EXPECT_TRUE(Says(said, "talks go 1 worse"));
    EXPECT_TRUE(Says(said, "minutes late"));
    EXPECT_TRUE(Says(said, "battery drains 90% faster"));
    EXPECT_TRUE(Says(said, "a new torso would add life"));

    const RobotFrame crawling = FrameOf(settings, [](RobotFrame& robot) {
        sim::Part(robot.body, sim::BodyPart::Legs).lost = true;
    });
    EXPECT_TRUE(Says(BodySentences(crawling, settings.body), "only to a hospital or a clinic"));
}
