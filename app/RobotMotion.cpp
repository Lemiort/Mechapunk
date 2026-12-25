// REQ-282
#include "RobotMotion.hpp"

#include <cmath>

namespace mechapunk {
namespace {

// Measured on the clips' first frame.
constexpr float kSeatShift = 0.28F;
constexpr float kBedShift = -0.85F;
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

float RobotClipTime(RobotAct act, std::uint64_t id, const RobotTime& time) {
    if (time.clipSeconds <= 0.0F) {
        return 0.0F;
    }
    const bool byGround = act == RobotAct::Walking && time.stride > 0.0F &&
                          time.metresPerPicture <= 0.25F * time.stride;
    const double rounds = byGround
                              ? time.walked / time.stride
                              : time.seconds / time.clipSeconds;
    double whole = 0.0;
    const double phase = std::modf(
        rounds + (static_cast<double>(id) * kSpread), &whole);
    return static_cast<float>(phase) * time.clipSeconds;
}

}  // namespace mechapunk
