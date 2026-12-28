// ValidateRobotItself: what of a robot can be checked without the city around
// it, for the robots of the city and the newcomers on their way to it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "WorldInternal.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// A part's condition is counted from 0 (destroyed) to whole, and whole is
// what a new part starts at (Body.hpp). The bound is the scale of the number,
// not a knob, so it is not a setting.
constexpr std::int32_t kMaxPartCondition = 1000;

// The five parts in the order `Body::parts` keeps them, which is the order of
// the enum (Body.hpp) and the order of the names the save writes for them
// (Save.cpp), so a message can name the part it found broken.
constexpr std::string_view kPartNames[] = {"head", "torso", "leftHand",
                                           "rightHand", "legs"};

}  // namespace

std::expected<void, std::string> ValidateRobotItself(const Robot& robot) {
    const auto fail = [](std::string why) { return std::unexpected(std::move(why)); };
    // At least one working day a week.
    constexpr std::uint32_t kWholeWeek = (1U << kDaysPerWeek) - 1;
    if ((robot.daysOff & kWholeWeek) == kWholeWeek ||
        robot.daysOff > kWholeWeek) {
        return fail(std::format("Robot '{}' has invalid days off",
                                robot.name));
    }
    if (robot.jobLevel > kMaxJobLevel) {
        return fail(std::format("Robot '{}' has a job level nobody can have", robot.name));
    }
    const auto inRange = [](std::int32_t need) {
        return need >= 0 && need <= Needs::kMax;
    };
    if (!inRange(robot.needs.charge) || !inRange(robot.needs.condition) ||
        !inRange(robot.needs.social) || !inRange(robot.needs.fun) ||
        robot.credits < 0 || robot.rentOwed < 0 || robot.wear < 0 ||
        robot.wear > kMaxWear) {
        return fail(std::format("Robot '{}' has needs or credits out of "
                                "range",
                                robot.name));
    }
    // REQ-067
    // The body (task L, steps L2a and L2b): five parts, each with a condition
    // between destroyed and whole, and a part that is lost has no condition
    // left. The head and the torso are never lost, because a robot without
    // one is scrapped instead of saved (step L3b), so a save that marks one
    // of them lost contradicts itself. Hands and legs can be lost: that is
    // what replaces them, step L12. The hand a robot works with is one of
    // its two hands. The cap of step L2b is the rule here: the head and the
    // torso are never in better condition than the robot's lasting damage
    // allows, `kMaxWear - wear` (the `CapBody` of Body.hpp, which step L3a
    // calls wherever wear grows). Hands and legs are not capped, because
    // step L12 replaces them outright.
    // The wear range is checked above, so the cap is never negative.
    const auto partCap = std::max(0, kMaxWear - robot.wear);
    for (std::size_t index = 0; index < robot.body.parts.size(); ++index) {
        const PartState& part = robot.body.parts[index];
        if (part.condition < 0 || part.condition > kMaxPartCondition) {
            return fail(std::format("Robot '{}' has a {} in condition {}, "
                                    "outside 0 to {}",
                                    robot.name, kPartNames[index],
                                    part.condition, kMaxPartCondition));
        }
        if (part.lost && part.condition != 0) {
            return fail(std::format("Robot '{}' has lost its {}, which still "
                                    "has condition {}",
                                    robot.name, kPartNames[index],
                                    part.condition));
        }
        if (index < 2 && part.lost) {  // Head and torso, in enum order.
            return fail(std::format("Robot '{}' has lost its {}, which a robot "
                                    "cannot live without",
                                    robot.name, kPartNames[index]));
        }
        // Step L2b: a basic part cannot be healthier than the wear says.
        if (index < 2 && part.condition > partCap) {
            return fail(std::format("Robot '{}' has a {} in condition {}, above "
                                    "the {} its wear {} allows",
                                    robot.name, kPartNames[index], part.condition,
                                    partCap, robot.wear));
        }
    }
    // A hand that breaks while it holds something keeps holding it until the
    // robot puts it down, so the rule counts the hands a robot still has,
    // not the ones that work (FreeHands counts those).
    const auto hands = static_cast<std::size_t>(
        !Part(robot.body, BodyPart::LeftHand).lost + !Part(robot.body, BodyPart::RightHand).lost);
    if (robot.held.size() > hands) {
        return fail(std::format("Robot '{}' holds {} items with {} hands", robot.name,
                                robot.held.size(), hands));
    }
    if (robot.body.dominantHand != BodyPart::LeftHand &&
        robot.body.dominantHand != BodyPart::RightHand) {
        return fail(std::format("Robot '{}' works with a hand that is neither "
                                "its left nor its right",
                                robot.name));
    }
    return {};
}

}  // namespace mechapunk::sim
