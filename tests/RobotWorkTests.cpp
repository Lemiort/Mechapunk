// Robots on shift work at what they stand or sit before.
// REQ-366
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include "Mesh.hpp"
#include "RobotTalks.hpp"
#include "RobotWork.hpp"
#include "SpotTasks.hpp"

using namespace mechapunk;

namespace {

constexpr double kPicture = 1.0 / 60.0;
constexpr double kLong = 1.0e9;  // It stays.

// How often robot `id` makes each movement in `minutes` of pictures.
std::map<RobotAct, int> Watch(std::uint64_t id, RobotAct pose, RobotTask task, double speed = 1.0, double leavesAt = kLong) {
    RobotTalks talks;
    std::map<RobotAct, int> made;
    RobotAct before = pose;
    for (int picture = 1; picture <= 60 * 240; ++picture) {
        const double seconds = picture * kPicture;
        talks.NewPicture(seconds, seconds * speed / 60.0, nullptr);
        const auto seen = talks.Show(id, pose, {}, 0.0F, task, leavesAt);
        made[seen.act] += seen.act != before || picture == 1 ? 1 : 0;
        before = seen.act;
    }
    return made;
}

}  // namespace

TEST(RobotWork, EachDoesWhatItsPlaceAsksWithPauses) {
    const auto machine = Watch(7, RobotAct::Standing, RobotTask::Machine);
    EXPECT_GT(machine.at(RobotAct::Using), 5);
    EXPECT_GT(machine.at(RobotAct::Fixing), 1);
    EXPECT_GT(machine.at(RobotAct::Standing), 5);
    EXPECT_GT(Watch(7, RobotAct::Standing, RobotTask::Bench).at(RobotAct::Reaching), 5);
    EXPECT_GT(Watch(7, RobotAct::Standing, RobotTask::Counter).at(RobotAct::Using), 5);
    EXPECT_GT(Watch(7, RobotAct::Standing, RobotTask::Bed).at(RobotAct::Reaching), 5);
    EXPECT_GT(Watch(7, RobotAct::Sitting, RobotTask::Desk).at(RobotAct::Typing), 5);
}

TEST(RobotWork, WhoHasNoTaskAndAFastCityOnlyRest) {
    EXPECT_EQ(Watch(7, RobotAct::Standing, RobotTask::None).size(), 1U);
    EXPECT_EQ(Watch(7, RobotAct::Sitting, RobotTask::None).size(), 1U);
    EXPECT_EQ(Watch(7, RobotAct::Standing, RobotTask::Machine, 1000.0).size(), 1U);
}

// REQ-367 REQ-368
TEST(RobotWork, GuestsAndTheIdleHaveTheirOwnWays) {
    EXPECT_GT(Watch(7, RobotAct::Standing, RobotTask::Arcade).at(RobotAct::Playing), 5);
    EXPECT_GT(Watch(7, RobotAct::Standing, RobotTask::Shelf).at(RobotAct::Reaching), 3);
    EXPECT_GT(Watch(7, RobotAct::Sitting, RobotTask::Table).at(RobotAct::Drinking), 5);
    EXPECT_GT(Watch(7, RobotAct::Standing, RobotTask::Dancing).at(RobotAct::Dancing), 5);
    const auto idle = Watch(7, RobotAct::Standing, RobotTask::Idle);
    EXPECT_GT(idle.at(RobotAct::Looking), 1);
    EXPECT_GT(idle.at(RobotAct::Folding), 1);
    EXPECT_GT(idle.at(RobotAct::Phoning), 1);
}

// Of ten idle robots at least three ways of standing are seen, nearly always.
TEST(RobotWork, NoCrowdStandsAlike) {
    RobotTalks talks;
    int alike = 0;
    int looks = 0;
    for (int picture = 1; picture <= 60 * 120; ++picture) {
        talks.NewPicture(picture * kPicture, picture * kPicture / 60.0, nullptr);
        std::set<RobotAct> ways;
        for (std::uint64_t robot = 1; robot <= 10; ++robot) {
            ways.insert(talks.Show(robot, RobotAct::Standing, {}, 0.0F, RobotTask::Idle, kLong).act);
        }
        if (picture > 60 * 10) {
            ++looks;
            alike += ways.size() < 3 ? 1 : 0;
        }
    }
    EXPECT_LT(alike * 10, looks);
}

// One that soon goes on begins nothing it could not end.
TEST(RobotWork, NobodyIsTornFromWhatItDoes) {
    for (const double speed : {1.0, 60.0}) {
        for (std::uint64_t robot = 1; robot < 30; ++robot) {
            RobotTalks talks;
            const double leaves = 20.0 * speed / 60.0;
            RobotAct last = RobotAct::Standing;
            for (int picture = 1; picture <= 60 * 20; ++picture) {
                talks.NewPicture(picture * kPicture, picture * kPicture * speed / 60.0, nullptr);
                last = talks.Show(robot, RobotAct::Standing, {}, 0.0F, RobotTask::Idle, leaves).act;
            }
            EXPECT_EQ(last, RobotAct::Standing);
        }
    }
}

TEST(RobotWork, WhatOneIsAtFollowsFromItsPlaceItsShiftAndTheHour) {
    using enum RobotTask;
    constexpr double kNoon = 720.0;
    constexpr double kEvening = 1260.0;
    EXPECT_EQ(TaskOf(Machine, true, false, true, false, kNoon, 1), Machine);
    EXPECT_EQ(TaskOf(Machine, false, true, true, false, kNoon, 1), Idle) << "a courier by a machine";
    EXPECT_EQ(TaskOf(Desk, false, true, false, false, kNoon, 1), None);
    EXPECT_EQ(TaskOf(Arcade, false, true, true, false, kNoon, 1), Arcade);
    EXPECT_EQ(TaskOf(Table, false, true, false, true, kNoon, 1), Table);
    EXPECT_EQ(TaskOf(Table, true, false, false, true, kNoon, 1), None) << "staff do not drink";
    EXPECT_EQ(TaskOf(None, false, true, false, false, kNoon, 1), None);
    EXPECT_EQ(TaskOf(Table, false, false, true, true, kEvening, 1), Idle) << "an officer on patrol";
    int dancers = 0;
    for (std::uint64_t robot = 0; robot < 100; ++robot) {
        EXPECT_EQ(TaskOf(None, false, true, true, true, kNoon, robot), Idle);
        EXPECT_EQ(TaskOf(None, false, true, true, false, kEvening, robot), Idle);
        EXPECT_EQ(TaskOf(None, true, false, true, true, kEvening, robot), Idle);
        EXPECT_EQ(TaskOf(None, false, false, true, true, kEvening, robot), Idle) << "an officer on patrol";
        dancers += TaskOf(None, false, true, true, true, kEvening, robot) == Dancing ? 1 : 0;
    }
    EXPECT_GT(dancers, 20);
    EXPECT_LT(dancers, 60);
}

TEST(RobotWork, TwoSideBySideAreNotInStep) {
    RobotTalks talks;
    int together = 0;
    int either = 0;
    for (int picture = 1; picture <= 60 * 240; ++picture) {
        talks.NewPicture(picture * kPicture, picture * kPicture / 60.0, nullptr);
        const auto one = talks.Show(20, RobotAct::Standing, {}, 0.0F, RobotTask::Machine, kLong);
        const auto two = talks.Show(21, RobotAct::Standing, {1.0F, 0.0F, 0.0F}, 0.0F, RobotTask::Machine, kLong);
        const bool oneWorks = one.act != RobotAct::Standing;
        const bool twoWorks = two.act != RobotAct::Standing;
        either += oneWorks || twoWorks ? 1 : 0;
        together += oneWorks && one.act == two.act && std::abs(*one.at - *two.at) < 0.1F ? 1 : 0;
    }
    EXPECT_LT(together * 10, either);
}

// A movement begins where the rest does and the rest goes on after it.
TEST(RobotWork, NobodyChangesItsPoseInAJump) {
    RobotTalks talks;
    RobotTalks::Seen before;
    for (int picture = 1; picture <= 60 * 240; ++picture) {
        talks.NewPicture(picture * kPicture, picture * kPicture / 60.0, nullptr);
        const auto seen = talks.Show(7, RobotAct::Standing, {}, 0.0F, RobotTask::Machine, kLong);
        if (picture > 1 && seen.act != before.act) {
            EXPECT_LT(*seen.at, 0.05F);
            if (before.act != RobotAct::Standing) {
                EXPECT_GT(*before.at, GestureSeconds(before.act) - 0.05);
            } else if (before.at) {
                EXPECT_GT(*before.at, RobotTalks::kStandingRest - 0.05);
            }
        }
        before = seen;
    }
}

// Spoken to at work, it finishes what it does before it turns, and then the
// first of the two speaks without missing its turn.
TEST(RobotWork, WhoWorksEndsThatAndThenTalks) {
    int busy = 0;
    for (std::uint64_t first = 1; first < 40; ++first) {
        RobotTalks talks;
        const std::uint64_t second = first + 100;
        const auto map = std::make_shared<const RobotTalkMap>(
            RobotTalkMap{{first, {.other = second, .since = 0.2, .first = true, .well = true}},
                         {second, {.other = first, .since = 0.2, .first = false, .well = true}}});
        RobotTalks::Seen before;
        bool atWork = false;
        double spoke = 0.0;
        for (int picture = 1; picture <= 60 * 40 && spoke == 0.0; ++picture) {
            const double seconds = picture * kPicture;
            // The talk begins after twelve seconds.
            talks.NewPicture(seconds, seconds / 60.0, seconds >= 12.0 ? map : nullptr);
            const auto one = talks.Show(first, RobotAct::Standing, {}, 0.0F, RobotTask::Machine, kLong);
            const auto two = talks.Show(second, RobotAct::Standing, {1.0F, 0.0F, 0.0F}, 0.0F, RobotTask::Machine, kLong);
            EXPECT_FALSE(IsPastime(one.act) && std::abs(one.yawDegrees) > 1.0F) << "it turns away from its work";
            EXPECT_FALSE(IsPastime(two.act) && std::abs(two.yawDegrees) > 1.0F);
            if (seconds >= 12.1) {
                atWork = atWork || IsPastime(one.act);
                spoke = one.act == RobotAct::Talking ? seconds : 0.0;
                EXPECT_NE(two.act, RobotAct::Talking) << "the other began";
                EXPECT_FALSE(one.act == RobotAct::Talking && IsPastime(two.act)) << "it talks to one at work";
            }
        }
        busy += atWork ? 1 : 0;
        // Both end their work, and at most one rest passes.
        EXPECT_GT(spoke, 0.0);
        EXPECT_LT(spoke, 12.0 + 5.2 + RobotTalks::kStandingRest + 0.3);
    }
    EXPECT_GT(busy, 5);
}

TEST(RobotWork, TheShippedMovementsAreAsLongAsTheCodeSays) {
    const SkinnedModelData data = LoadSkinnedModelData(MECHAPUNK_ROBOT_DIR "/clips.glb");
    for (const RobotAct act : {RobotAct::Using, RobotAct::Reaching, RobotAct::Fixing, RobotAct::Typing, RobotAct::Playing, RobotAct::Drinking,
                               RobotAct::Dancing, RobotAct::Folding, RobotAct::Phoning, RobotAct::Looking}) {
        const auto clip = std::ranges::find(data.animations.clips, RobotClipName(act), &AnimationClip::name);
        ASSERT_NE(clip, data.animations.clips.end());
        EXPECT_NEAR(clip->durationSeconds, GestureSeconds(act), 0.02);
    }
}

TEST(SpotTasks, AreByWhatAPlaceIsBefore) {
    const auto piece = [](Ornament ornament) {
        KitPiece made;
        made.ornament = ornament;
        made.minimum = {-0.7F, 0.0F, 0.0F};
        made.maximum = {0.7F, 1.0F, 0.65F};
        return made;
    };
    const auto task = [&](Ornament ornament, mechapunk::Pose pose, float z, float yaw) {
        const KitPiece made = piece(ornament);
        const std::array<const KitPiece*, 1> furniture{&made};
        std::array<Spot, 1> spots{Spot{.position = {0.0F, 0.0F, z}, .yawDegrees = yaw, .pose = pose}};
        FindTasks(spots, furniture);
        return spots[0].task;
    };
    EXPECT_EQ(task(Ornament::Machine, mechapunk::Pose::Standing, 1.25F, 180.0F), RobotTask::Machine);
    EXPECT_EQ(task(Ornament::Workbench, mechapunk::Pose::Standing, 0.95F, 180.0F), RobotTask::Bench);
    EXPECT_EQ(task(Ornament::BarCounter, mechapunk::Pose::Standing, -0.3F, 0.0F), RobotTask::Counter);
    EXPECT_EQ(task(Ornament::HospitalBed, mechapunk::Pose::Standing, 0.95F, 180.0F), RobotTask::Bed);
    EXPECT_EQ(task(Ornament::Desk, mechapunk::Pose::Sitting, 1.0F, 180.0F), RobotTask::Desk);
    // A visitor's chair, behind the screen.
    EXPECT_EQ(task(Ornament::Desk, mechapunk::Pose::Sitting, -0.35F, 0.0F), RobotTask::None);
    // With its back to it, too far away, or at what nobody works at.
    EXPECT_EQ(task(Ornament::Desk, mechapunk::Pose::Sitting, 1.0F, 0.0F), RobotTask::None);
    EXPECT_EQ(task(Ornament::Machine, mechapunk::Pose::Standing, 1.7F, 180.0F), RobotTask::None);
    EXPECT_EQ(task(Ornament::CafeTable, mechapunk::Pose::Sitting, 1.0F, 0.0F), RobotTask::None);
    EXPECT_EQ(task(Ornament::CafeTable, mechapunk::Pose::Sitting, 1.0F, 180.0F), RobotTask::Table);
    EXPECT_EQ(task(Ornament::ArcadeCabinet, mechapunk::Pose::Standing, 0.95F, 180.0F), RobotTask::Arcade);
    EXPECT_EQ(task(Ornament::ShopShelf, mechapunk::Pose::Standing, 0.95F, 180.0F), RobotTask::Shelf);
}
