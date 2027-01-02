#pragma once

// Which clip a robot plays and how far into it (task T041, REQ-282;
// specs/004-animated-robots/research.md R8). Pure.

#include <cstdint>
#include <string_view>

namespace mechapunk {

enum class RobotAct : std::uint8_t { Walking, Standing, Sitting, Lying, ClimbingUp, ClimbingDown,
                                     Talking, TalkingSeated, Agreeing, Refusing,
                                     Using, Reaching, Fixing, Typing,
                                     Playing, Drinking, Dancing, Folding, Phoning, Looking };

// What a robot on its way does. One that is carried or waits - in a lift, at its
// doors, for a train - stands. `climb`: 1 up stairs, -1 down.
// REQ-352, REQ-353
[[nodiscard]] constexpr RobotAct ActOnTheWay(bool seated, bool riding, float speed, int climb) {
    if (seated) {
        return RobotAct::Sitting;
    }
    if (riding || speed <= 0.0F) {
        return RobotAct::Standing;
    }
    return climb > 0 ? RobotAct::ClimbingUp : climb < 0 ? RobotAct::ClimbingDown : RobotAct::Walking;
}

// The clip's name in clips.glb.
[[nodiscard]] std::string_view RobotClipName(RobotAct act);

// Whether it does that on a seat.
[[nodiscard]] bool IsSeated(RobotAct act);

// How far a clip's origin is moved along the robot's heading, in metres, so
// that the body lands where a seat expects it: the seated clip's hips are
// behind its origin. The lying clip lies around its origin, and a bed's spot is
// the middle of the bed (REQ-332).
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
    // So many steps up the stairs it is on.
    float steps{};
};

// The time into the clip: walkers by their rounds, the others by the clock.
// Robots differ by their id. On stairs the steps alone tell it, two a round, so
// that the feet are on them: the left one on the even, the right one on the odd.
// REQ-352
[[nodiscard]] float RobotClipTime(RobotAct act, std::uint64_t id,
                                  const RobotTime& time);

}  // namespace mechapunk
