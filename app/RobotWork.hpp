#pragma once

// What robots are seen to do at their places: at work, as guests, and with
// nothing to do. Pure.
// REQ-366 REQ-367 REQ-368

#include <cstdint>
#include <optional>

#include "RobotMotion.hpp"

namespace mechapunk {

// What a robot is at: what its place is before, for who works there; for
// guests an arcade machine, a shelf or a table; the dance floor; or nothing.
enum class RobotTask : std::uint8_t { None, Machine, Bench, Counter, Bed, Desk, Arcade, Shelf, Table, Dancing, Idle };

[[nodiscard]] constexpr bool IsSeated(RobotTask task) { return task == RobotTask::Desk || task == RobotTask::Table; }

// What a robot is at whose place is before `at`. Who is neither at work there
// nor a guest, as an officer on patrol, is only idle. On the free floor of a bar some
// guests dance from six in the evening until two; whoever else stands and has
// nothing to do is idle. `minute` is that of the day.
[[nodiscard]] RobotTask TaskOf(RobotTask at, bool works, bool guest, bool stands, bool bar, double minute, std::uint64_t robot);

// What a robot at its `task` does next, the `round`-th time it is free to; now
// and then it only rests. Always the same for the same robot and round.
[[nodiscard]] std::optional<RobotAct> NextPastime(RobotTask task, std::uint64_t robot, std::uint64_t round);

// Whether it is one of those.
[[nodiscard]] constexpr bool IsPastime(RobotAct act) {
    return act == RobotAct::Using || act == RobotAct::Reaching || act == RobotAct::Fixing || act == RobotAct::Typing ||
           act == RobotAct::Playing || act == RobotAct::Drinking || act == RobotAct::Dancing || act == RobotAct::Folding ||
           act == RobotAct::Phoning || act == RobotAct::Looking;
}

// How long a movement takes that is made once, in seconds (clips.glb); 0 for
// those that go on and on.
[[nodiscard]] constexpr double GestureSeconds(RobotAct act) {
    switch (act) {
        case RobotAct::Talking:
        case RobotAct::TalkingSeated:
            return 5.87;
        case RobotAct::Agreeing:
        case RobotAct::Refusing:
        case RobotAct::Reaching:
            return 2.5;
        case RobotAct::Using:
            return 2.0;
        case RobotAct::Fixing:
            return 5.2;
        case RobotAct::Typing:
        case RobotAct::Playing:
            return 5.0;
        case RobotAct::Drinking:
        case RobotAct::Looking:
            return 4.0;
        case RobotAct::Dancing:
            return 8.0;
        case RobotAct::Folding:
            return 7.5;
        case RobotAct::Phoning:
            return 8.8;
        default:
            return 0.0;
    }
}

}  // namespace mechapunk
