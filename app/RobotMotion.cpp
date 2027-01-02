// REQ-282
#include "RobotMotion.hpp"

#include <algorithm>
#include <cmath>

namespace mechapunk {
namespace {

// Measured on the clip's first frame.
constexpr float kSeatShift = 0.28F;
// The most of a round the legs go on by in one picture.
constexpr float kLargestStep = 0.25F;
// The golden ratio's fraction spreads neighbouring ids far apart.
constexpr double kSpread = 0.6180339887498949;

}  // namespace

std::string_view RobotClipName(RobotAct act) {
    switch (act) {
        case RobotAct::Walking:
            return "Walk";
        case RobotAct::Standing:
            return "Stand";
        case RobotAct::Sitting:
            return "Sit";
        case RobotAct::Lying:
            return "Lie";
        case RobotAct::ClimbingUp:
            return "StairsUp";
        case RobotAct::ClimbingDown:
            return "StairsDown";
        case RobotAct::Talking:
            return "Talk";
        case RobotAct::TalkingSeated:
            return "SitTalk";
        case RobotAct::Agreeing:
            return "Nod";
        case RobotAct::Refusing:
            return "Shake";
        case RobotAct::Using:
            return "Use";
        case RobotAct::Reaching:
            return "Reach";
        case RobotAct::Fixing:
            return "Fix";
        case RobotAct::Typing:
            return "Type";
        case RobotAct::Playing:
            return "Play";
        case RobotAct::Drinking:
            return "Drink";
        case RobotAct::Dancing:
            return "Dance";
        case RobotAct::Folding:
            return "Fold";
        case RobotAct::Phoning:
            return "Phone";
        case RobotAct::Looking:
            return "Look";
    }
    return "Stand";
}

bool IsSeated(RobotAct act) {
    return act == RobotAct::Sitting || act == RobotAct::TalkingSeated || act == RobotAct::Typing || act == RobotAct::Drinking;
}

float RobotClipShift(RobotAct act) {
    return IsSeated(act) ? kSeatShift : 0.0F;
}

float RobotWalkRounds(float metres, float stride, float seconds,
                      float clipSeconds) {
    if (stride > 0.0F && metres <= kLargestStep * stride) {
        return metres / stride;
    }
    return clipSeconds > 0.0F ? std::min(seconds / clipSeconds, kLargestStep)
                              : 0.0F;
}

float RobotClipTime(RobotAct act, std::uint64_t id, const RobotTime& time) {
    if (time.clipSeconds <= 0.0F) {
        return 0.0F;
    }
    if (act == RobotAct::ClimbingUp || act == RobotAct::ClimbingDown) {
        const float rounds = time.steps * (act == RobotAct::ClimbingUp ? 0.5F : -0.5F);
        return (rounds - std::floor(rounds)) * time.clipSeconds;
    }
    const double rounds = act == RobotAct::Walking
                              ? time.rounds
                              : time.seconds / time.clipSeconds;
    double whole = 0.0;
    const double phase = std::modf(
        rounds + (static_cast<double>(id) * kSpread), &whole);
    return static_cast<float>(phase) * time.clipSeconds;
}

}  // namespace mechapunk
