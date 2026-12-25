// REQ-282
#include "RobotMotion.hpp"

#include <algorithm>
#include <cmath>

namespace mechapunk {
namespace {

// Measured on the clips' first frame.
constexpr float kSeatShift = 0.28F;
constexpr float kBedShift = -0.85F;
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
    }
    return "Stand";
}

float RobotClipShift(RobotAct act) {
    if (act == RobotAct::Sitting) {
        return kSeatShift;
    }
    return act == RobotAct::Lying ? kBedShift : 0.0F;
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
    const double rounds = act == RobotAct::Walking
                              ? time.rounds
                              : time.seconds / time.clipSeconds;
    double whole = 0.0;
    const double phase = std::modf(
        rounds + (static_cast<double>(id) * kSpread), &whole);
    return static_cast<float>(phase) * time.clipSeconds;
}

}  // namespace mechapunk
