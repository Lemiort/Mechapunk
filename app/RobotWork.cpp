// REQ-366 REQ-367 REQ-368
// See RobotWork.hpp.
#include "RobotWork.hpp"

#include <array>
#include <utility>

namespace mechapunk {

RobotTask TaskOf(RobotTask at, bool works, bool guest, bool stands, bool bar, double minute, std::uint64_t robot) {
    // Staff fill the shelves, but do not play or drink.
    const bool pleasure = at == RobotTask::Arcade || at == RobotTask::Table;
    if (at != RobotTask::None && ((works && !pleasure) || (guest && (pleasure || at == RobotTask::Shelf)))) {
        return at;
    }
    if (!stands) {
        return RobotTask::None;
    }
    constexpr double kEvening = 18.0 * 60.0;
    constexpr double kNight = 2.0 * 60.0;
    const bool dances = bar && guest && (minute >= kEvening || minute < kNight) && (robot * 2654435761ULL >> 9U) % 5U < 2U;
    return dances ? RobotTask::Dancing : RobotTask::Idle;
}

std::optional<RobotAct> NextPastime(RobotTask task, std::uint64_t robot, std::uint64_t round) {
    std::uint64_t mixed = (robot * 0x9E3779B97F4A7C15ULL) ^ ((round + 1U) * 0xBF58476D1CE4E5B9ULL);
    mixed ^= mixed >> 31U;
    mixed *= 0x94D049BB133111EBULL;
    const std::uint64_t drawn = (mixed ^ (mixed >> 29U)) % 100U;
    // Of a hundred times, how often it does the one and the other.
    using Often = std::pair<RobotAct, std::uint64_t>;
    std::array<Often, 3> often{Often{RobotAct::Standing, 0}, Often{RobotAct::Standing, 0}, Often{RobotAct::Standing, 0}};
    switch (task) {
        case RobotTask::Machine:
            often[0] = {RobotAct::Using, 55};
            often[1] = {RobotAct::Fixing, 15};
            break;
        case RobotTask::Bench:
            often[0] = {RobotAct::Reaching, 50};
            often[1] = {RobotAct::Using, 20};
            break;
        case RobotTask::Counter:
            often[0] = {RobotAct::Using, 30};
            often[1] = {RobotAct::Reaching, 10};
            break;
        case RobotTask::Bed:
            often[0] = {RobotAct::Reaching, 35};
            often[1] = {RobotAct::Using, 15};
            break;
        case RobotTask::Desk:
            often[0] = {RobotAct::Typing, 80};
            break;
        case RobotTask::Arcade:
            often[0] = {RobotAct::Playing, 85};
            break;
        case RobotTask::Shelf:
            often[0] = {RobotAct::Reaching, 30};
            often[1] = {RobotAct::Looking, 20};
            break;
        case RobotTask::Table:
            often[0] = {RobotAct::Drinking, 22};
            break;
        case RobotTask::Dancing:
            often[0] = {RobotAct::Dancing, 85};
            break;
        case RobotTask::Idle:
            often = {Often{RobotAct::Looking, 22}, Often{RobotAct::Folding, 16}, Often{RobotAct::Phoning, 8}};
            break;
        case RobotTask::None:
            return std::nullopt;
    }
    std::uint64_t upTo = 0;
    for (const auto& [act, times] : often) {
        upTo += times;
        if (drawn < upTo) {
            return act;
        }
    }
    return std::nullopt;
}

}  // namespace mechapunk
