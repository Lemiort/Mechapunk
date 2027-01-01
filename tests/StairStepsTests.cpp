// REQ-352: robots on stairs have their feet on the steps.
// REQ-353: robots that are carried or wait stand.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

#include "InteriorCut.hpp"
#include "Mesh.hpp"
#include "PlanWays.hpp"
#include "RobotHand.hpp"
#include "RobotMotion.hpp"
#include "RouteWalks.hpp"
#include "mechapunk/sim/World.hpp"

using namespace mechapunk;

namespace {

// Of scripts/robot_stair_clips.py.
constexpr float kRise = 0.18F;
constexpr float kTread = 0.28F;

// The top of the stair's pieces under a point of a floor, 0 where there are none.
float StepUnder(const InteriorRead& read, std::uint32_t floor, glm::vec3 at) {
    const float base = (static_cast<float>(floor) * read.params.floorHeight) + read.params.slabThickness;
    float top = 0.0F;
    for (const KitPiece& piece : read.pieces) {
        const bool under = piece.minimum.x < at.x && piece.maximum.x > at.x && piece.minimum.z < at.z && piece.maximum.z > at.z;
        if (piece.kind == PieceKind::Slab && piece.floor == floor && under && std::abs(piece.maximum.y - base - at.y) < 0.15F) {
            top = std::max(top, piece.maximum.y - base);
        }
    }
    return top;
}

}  // namespace

TEST(StairSteps, TheWayIsAsHighAsEveryStep) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    int steps = 0;
    int split = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        if (!HasKit(building.style) || building.floors < 3) {
            continue;
        }
        const InteriorReplan replan = ReplanInterior(building, {});
        const InteriorRead& read = replan.reads.at(replan.floorRead.at(1));
        const Stair stair = StairOf(read.params, read.interior);
        const glm::vec3 shift{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
        const std::vector<NavPoint> way = StairPoints(stair, 2, 1);
        for (std::size_t index = 1; index < way.size(); ++index) {
            const NavPoint& a = way[index - 1];
            const NavPoint& b = way[index];
            if (a.steps < 0.0F || b.steps < 0.0F || a.steps == b.steps) {
                EXPECT_LT(std::abs(a.position.y - b.position.y), 1e-3F) << building.name << ": level off the steps";
                continue;
            }
            // From the floor above, or from the half landing.
            const glm::vec3 from = a.floor == 2 ? a.position + glm::vec3{0.0F, read.params.floorHeight, 0.0F} : a.position;
            EXPECT_FLOAT_EQ(a.steps - b.steps, static_cast<float>(stair.flight));
            for (int step = 1; step < stair.flight; ++step) {
                const glm::vec3 at = glm::mix(from, b.position, static_cast<float>(step) / static_cast<float>(stair.flight));
                EXPECT_NEAR(StepUnder(read, 1, at - shift), at.y, 0.01F) << building.name << " step " << step;
                ++steps;
            }
        }
        // The whole way down, in its short pieces.
        const auto top = static_cast<std::uint32_t>(building.floors - 1);
        if (read.interior.floors.back().floor < top) {
            continue;
        }
        for (const NavPoint& point : WayFromCore(read.params, read.interior, top)) {
            if (point.steps >= 0.0F && read.params.style != LabStyle::CityHall) {
                const float high = point.position.y / stair.rise;
                EXPECT_NEAR(std::remainder(high - point.steps, 2.0F * static_cast<float>(stair.flight)), 0.0F, 0.01F) << building.name;
                EXPECT_LE(point.position.y, read.params.floorHeight + 1e-3F) << building.name;
                ++split;
            }
        }
    }
    EXPECT_GT(steps, 200);
    EXPECT_GT(split, 200);
}

TEST(StairSteps, AFootOnAStepStaysThere) {
    const SkinnedModelData data = LoadSkinnedModelData((std::filesystem::path{MECHAPUNK_ROBOT_DIR} / "clips.glb").string());
    for (const RobotAct act : {RobotAct::ClimbingUp, RobotAct::ClimbingDown}) {
        const std::string name{RobotClipName(act)};
        const auto clip = std::ranges::find(data.animations.clips, name, &AnimationClip::name);
        ASSERT_NE(clip, data.animations.clips.end()) << name;
        const float ahead = act == RobotAct::ClimbingUp ? kTread : -kTread;
        for (const auto& [joint, own] : {std::pair{"mixamorig:LeftFoot", 4.0F}, std::pair{"mixamorig:RightFoot", 5.0F}}) {
            const std::vector<glm::vec3> way = JointWay(data.animations.skeleton, *clip, joint);
            const auto foot = [&](float steps) {
                const float seconds = RobotClipTime(act, 7, {.clipSeconds = clip->durationSeconds, .steps = steps});
                return OnJointWay(way, seconds, clip->durationSeconds) + glm::vec3{0.0F, steps * kRise, steps * ahead};
            };
            const glm::vec3 stands = foot(own);
            EXPECT_NEAR(stands.y - (own * kRise), 0.095F, 0.02F) << name << ' ' << joint << ": on its step";
            for (const float off : {-0.25F, -0.1F, 0.1F, 0.25F}) {
                EXPECT_LT(glm::distance(foot(own + off), stands), 0.015F) << name << ' ' << joint << ' ' << off;
            }
            // Between its steps it is over the one it passes.
            EXPECT_GT(foot(own + 1.0F).y - ((own + 1.0F) * kRise), 0.1F) << name << ' ' << joint;
        }
    }
}

TEST(StairSteps, AStationsStairsAreClimbedStepByStep) {
    for (const bool above : {true, false}) {
        const Stairs stairs{.top = {1.0F, above ? 0.5F : -0.5F, 0.0F}, .bottom = {0.25F, 0.0F, 0.0F}, .steps = 50};
        for (const bool toPlatform : {true, false}) {
            std::vector<WalkPoint> walk;
            route_detail::PushStairs(walk, stairs, toPlatform);
            ASSERT_EQ(walk.size(), 4U);
            EXPECT_EQ(walk.front().position, toPlatform ? stairs.bottom : stairs.top);
            EXPECT_EQ(walk.back().position, toPlatform ? stairs.top : stairs.bottom);
            for (std::size_t index = 1; index < walk.size(); ++index) {
                const WalkPoint& a = walk[index - 1];
                const WalkPoint& b = walk[index];
                if (a.steps >= 0.0F && b.steps >= 0.0F) {
                    EXPECT_NEAR(b.position.y - a.position.y, (b.steps - a.steps) * 0.01F, 1e-5F);
                } else {
                    EXPECT_FLOAT_EQ(a.position.y, b.position.y);
                }
            }
        }
    }
}

TEST(StairSteps, WhoIsCarriedOrWaitsStands) {
    EXPECT_EQ(ActOnTheWay(false, false, 1.0F, 0), RobotAct::Walking);
    EXPECT_EQ(ActOnTheWay(false, false, 1.0F, 1), RobotAct::ClimbingUp);
    EXPECT_EQ(ActOnTheWay(false, false, 1.0F, -1), RobotAct::ClimbingDown);
    EXPECT_EQ(ActOnTheWay(false, false, 0.0F, 0), RobotAct::Standing) << "in a lift or at its doors";
    EXPECT_EQ(ActOnTheWay(false, true, 1.0F, 0), RobotAct::Standing) << "on a train";
    EXPECT_EQ(ActOnTheWay(true, true, 0.0F, 0), RobotAct::Sitting);
}
