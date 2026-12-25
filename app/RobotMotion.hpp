#pragma once

// Which clip a robot plays and how far into it (task T041, REQ-282;
// specs/004-animated-robots/research.md R8). Pure.

#include <cstdint>
#include <string_view>

namespace mechapunk {

enum class RobotAct : std::uint8_t { Walking, Standing, Sitting, Lying };

// The clip's name in clips.glb.
[[nodiscard]] std::string_view RobotClipName(RobotAct act);

// How far a clip's origin is moved along the robot's heading, in metres, so
// that the body lands where a seat or a bed expects it: the seated clip's
// hips are behind its origin, and the lying clip lies around its origin while
// a bed's spot is at the sleeper's feet.
[[nodiscard]] float RobotClipShift(RobotAct act);

// How many rounds of the walking clip a walker's legs go on by in one picture,
// in which it covers `metres` and `seconds` pass: by the ground, so feet
// follow it, unless that is more than a quarter of a `stride` (the metres of
// ground in one round), when the legs keep their own pace. The rounds are added
// up, so a change between the two never makes the legs jump.
[[nodiscard]] float RobotWalkRounds(float metres, float stride, float seconds,
                                    float clipSeconds);

struct RobotTime {
    // Rounds of the walking clip so far.
    double rounds{};
    // Real seconds the city has run, standing still while it is paused.
    double seconds{};
    float clipSeconds{};
};

// The time into the clip: walkers by their rounds, the others by the clock.
// Robots differ by their id.
[[nodiscard]] float RobotClipTime(RobotAct act, std::uint64_t id,
                                  const RobotTime& time);

}  // namespace mechapunk
