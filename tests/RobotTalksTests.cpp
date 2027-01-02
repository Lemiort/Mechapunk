// Robots that talk turn to each other, take turns and answer.
// REQ-365
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <set>
#include <utility>

#include "Mesh.hpp"
#include "RobotTalks.hpp"

using namespace mechapunk;

namespace {

constexpr double kPicture = 1.0 / 60.0;
constexpr double kMinute = 60.0;  // Real seconds at speed 1.

// Two robots, 1 beginning the talk, a metre and a half apart along x; each at
// first faces +z.
struct Room {
    RobotTalks talks;
    std::shared_ptr<const RobotTalkMap> map = std::make_shared<const RobotTalkMap>(
        RobotTalkMap{{1, {.other = 2, .since = 100.0, .first = true, .well = true}},
                     {2, {.other = 1, .since = 100.0, .first = false, .well = true}}});
    double seconds{10.0};
    double tick{100.0};
    float apart{1.5F};
    RobotAct act{RobotAct::Standing};
    float oneFaces{0.0F};
    float twoFaces{0.0F};
    RobotTalks::Seen one;
    std::optional<RobotTalks::Seen> two;
    bool twoThere{true};

    void Picture(double step = kPicture, double speed = 1.0) {
        seconds += step;
        tick += step * speed / kMinute;
        talks.NewPicture(seconds, tick, map);
        one = talks.Show(1, act, {0.0F, 0.0F, 0.0F}, oneFaces);
        two = twoThere ? std::optional{talks.Show(2, act, {apart, 0.0F, 0.0F}, twoFaces)} : std::nullopt;
    }
    void Run(double length, double speed = 1.0) {
        for (double past = 0.0; past < length; past += kPicture) {
            Picture(kPicture, speed);
        }
    }
};

}  // namespace

TEST(RobotTalks, TheTwoTurnToEachOtherAndOneSpeaks) {
    Room room;
    room.Run(RobotTalks::kStandingRest + 0.1);
    EXPECT_NEAR(room.one.yawDegrees, 90.0F, 0.1F);
    EXPECT_NEAR(room.two->yawDegrees, -90.0F, 0.1F);
    EXPECT_EQ(room.one.act, RobotAct::Talking);
    EXPECT_NE(room.two->act, RobotAct::Talking);
}

TEST(RobotTalks, TheyTakeTurnsAndNeverSpeakAtOnce) {
    for (const bool well : {true, false}) {
        Room room;
        room.map = std::make_shared<const RobotTalkMap>(
            RobotTalkMap{{1, {.other = 2, .since = 100.0, .first = true, .well = well}},
                         {2, {.other = 1, .since = 100.0, .first = false, .well = well}}});
        std::set<int> spoke;
        std::set<RobotAct> answers;
        for (int picture = 0; picture < 60 * 110; ++picture) {
            room.Picture();
            const bool one = room.one.act == RobotAct::Talking;
            const bool two = room.two->act == RobotAct::Talking;
            EXPECT_FALSE(one && two);
            if (one) {
                spoke.insert(1);
                answers.insert(room.two->act);
            }
            if (two) {
                spoke.insert(2);
                answers.insert(room.one.act);
            }
        }
        EXPECT_EQ(spoke.size(), 2U);
        EXPECT_EQ(answers.contains(RobotAct::Agreeing), well);
        EXPECT_EQ(answers.contains(RobotAct::Refusing), !well);
    }
}

TEST(RobotTalks, NobodyTurnsOrChangesItsPoseInAJump) {
    for (const RobotAct act : {RobotAct::Standing, RobotAct::Sitting}) {
        Room room;
        room.act = act;
        if (act == RobotAct::Sitting) {
            room.oneFaces = 90.0F;
            room.twoFaces = -90.0F;
        }
        const float faces = room.oneFaces;
        const double rest = act == RobotAct::Sitting ? RobotTalks::kSeatedRest : RobotTalks::kStandingRest;
        // How far the two are into their movements, and how long those are.
        const auto at = [&](const RobotTalks::Seen& seen) {
            return seen.at ? static_cast<double>(*seen.at)
                           : RobotClipTime(act, 1, {.seconds = room.seconds, .clipSeconds = static_cast<float>(rest)});
        };
        const auto length = [&](RobotAct shown) {
            return shown == act ? rest : shown == RobotAct::Agreeing ? RobotTalks::kAnswer : RobotTalks::kSpeech;
        };
        // In the first two the talk may find them turned already.
        room.Picture();
        room.Picture();
        RobotTalks::Seen before = room.one;
        double was = at(before);
        int gestures = 0;
        for (int picture = 0; picture < 60 * 400; ++picture) {
            room.Picture();
            EXPECT_LE(std::abs(std::remainder(room.one.yawDegrees - before.yawDegrees, 360.0F)), (RobotTalks::kTurning * kPicture) + 0.01);
            const double now = at(room.one);
            if (room.one.act != before.act) {
                // Every movement begins and ends in the same pose.
                EXPECT_GT(was, length(before.act) - 0.05);
                EXPECT_LT(now, 0.05);
                ++gestures;
            } else {
                const double step = now - was;
                EXPECT_LT(step < 0.0 ? step + length(room.one.act) : step, 0.05);
            }
            before = room.one;
            was = now;
        }
        EXPECT_GT(gestures, 4);
        // The talk is over after some minutes: it is as its place has it.
        EXPECT_EQ(room.one.act, act);
        EXPECT_NEAR(room.one.yawDegrees, faces, 0.1F);
    }
}

TEST(RobotTalks, OneThatWalksOffTurnsToItsWay) {
    Room room;
    room.Run(4.0);
    ASSERT_NEAR(room.one.yawDegrees, 90.0F, 0.1F);
    float yaw = room.one.yawDegrees;
    room.act = RobotAct::Walking;
    for (int picture = 0; picture < 60; ++picture) {
        room.Picture();
        EXPECT_EQ(room.one.act, RobotAct::Walking);
        EXPECT_LE(std::abs(room.one.yawDegrees - yaw), (RobotTalks::kTurning * kPicture) + 0.01);
        yaw = room.one.yawDegrees;
    }
    EXPECT_NEAR(yaw, 0.0F, 0.1F);
}

TEST(RobotTalks, OnAnOpenedFloorATalkIsUnderWay) {
    Room room;
    room.tick = 101.0;  // A minute into the talk.
    room.Picture();
    room.Picture();
    room.Picture(0.0);
    EXPECT_NEAR(room.one.yawDegrees, 90.0F, 0.1F);
    EXPECT_NEAR(room.two->yawDegrees, -90.0F, 0.1F);
}

TEST(RobotTalks, OneThatSitsSpeaksInItsSeat) {
    Room room;
    room.act = RobotAct::Sitting;
    room.oneFaces = 60.0F;
    room.twoFaces = -90.0F;
    room.Run(RobotTalks::kSeatedRest + 0.1);
    EXPECT_EQ(room.one.act, RobotAct::TalkingSeated);
    EXPECT_FLOAT_EQ(room.one.yawDegrees, 60.0F);
    EXPECT_EQ(room.two->act, RobotAct::Sitting);
}

TEST(RobotTalks, OnlyThoseNearEachOtherAreSeenToTalk) {
    Room far;
    far.apart = RobotTalks::kNear + 0.1F;
    far.Run(3.0);
    EXPECT_EQ(far.one.act, RobotAct::Standing);
    EXPECT_FLOAT_EQ(far.one.yawDegrees, 0.0F);
    Room silent;
    silent.map = std::make_shared<const RobotTalkMap>();
    silent.Run(3.0);
    EXPECT_EQ(silent.one.act, RobotAct::Standing);
    Room alone;
    alone.twoThere = false;
    alone.Run(3.0);
    EXPECT_EQ(alone.one.act, RobotAct::Standing);
}

// One of them has its back to the other: it would seem to talk to nobody.
TEST(RobotTalks, SeatedOnesTalkOnlyToWhomTheyHaveBeforeThem) {
    for (const auto& [one, two] : {std::pair{-90.0F, -90.0F}, std::pair{90.0F, 90.0F}, std::pair{0.0F, -90.0F}}) {
        Room room;
        room.act = RobotAct::Sitting;
        room.oneFaces = one;
        room.twoFaces = two;
        for (int picture = 0; picture < 60 * 30; ++picture) {
            room.Picture();
            EXPECT_EQ(room.one.act, RobotAct::Sitting);
            EXPECT_EQ(room.two->act, RobotAct::Sitting);
        }
    }
}

TEST(RobotTalks, NobodyBeginsToSpeakToOneThatHasLeft) {
    Room room;
    room.Run(0.5);
    ASSERT_EQ(room.one.act, RobotAct::Standing);
    room.twoThere = false;
    for (int picture = 0; picture < 60 * 30; ++picture) {
        room.Picture();
        EXPECT_EQ(room.one.act, RobotAct::Standing);
    }
    EXPECT_NEAR(room.one.yawDegrees, 0.0F, 0.1F);
}

TEST(RobotTalks, OneLeftAloneEndsItsSpeechAndTurnsBack) {
    Room room;
    room.Run(3.0);
    room.twoThere = false;
    room.Picture();
    EXPECT_EQ(room.one.act, RobotAct::Talking);
    room.Run(10.0);
    EXPECT_EQ(room.one.act, RobotAct::Standing);
    EXPECT_NEAR(room.one.yawDegrees, 0.0F, 0.1F);
}

TEST(RobotTalks, APausedTalkHoldsStillAndAFastCityHasNone) {
    Room room;
    room.Run(3.0);
    const RobotTalks::Seen before = room.one;
    room.Picture(0.0);
    EXPECT_EQ(room.one.act, before.act);
    EXPECT_FLOAT_EQ(*room.one.at, *before.at);
    EXPECT_FLOAT_EQ(room.one.yawDegrees, before.yawDegrees);
    Room fast;
    fast.talks.NewPicture(fast.seconds, fast.tick, fast.map);
    fast.Run(0.1, 1000.0);
    EXPECT_EQ(fast.one.act, RobotAct::Standing);
    // One under way ends when the city speeds up.
    ASSERT_EQ(room.one.act, RobotAct::Talking);
    room.Run(0.2, 1000.0);
    EXPECT_EQ(room.one.act, RobotAct::Standing);
    EXPECT_FLOAT_EQ(room.one.yawDegrees, 0.0F);
}

// What the code takes for the length of the movements is theirs.
TEST(RobotTalks, TheShippedMovementsAreAsLongAsTheCodeSays) {
    const SkinnedModelData data = LoadSkinnedModelData(MECHAPUNK_ROBOT_DIR "/clips.glb");
    for (const auto& [act, length] : {std::pair{RobotAct::Standing, RobotTalks::kStandingRest},
                                      std::pair{RobotAct::Sitting, RobotTalks::kSeatedRest},
                                      std::pair{RobotAct::Talking, RobotTalks::kSpeech},
                                      std::pair{RobotAct::TalkingSeated, RobotTalks::kSpeech},
                                      std::pair{RobotAct::Agreeing, RobotTalks::kAnswer},
                                      std::pair{RobotAct::Refusing, RobotTalks::kAnswer}}) {
        const auto clip = std::ranges::find(data.animations.clips, RobotClipName(act), &AnimationClip::name);
        ASSERT_NE(clip, data.animations.clips.end());
        EXPECT_NEAR(clip->durationSeconds, length, 0.02);
    }
}
