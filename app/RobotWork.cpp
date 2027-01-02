// REQ-366
// See RobotWork.hpp.
#include "RobotWork.hpp"

#include <array>
#include <utility>

namespace mechapunk {

std::optional<RobotAct> NextWork(RobotTask task, std::uint64_t robot, std::uint64_t round) {
    std::uint64_t mixed = (robot * 0x9E3779B97F4A7C15ULL) ^ ((round + 1U) * 0xBF58476D1CE4E5B9ULL);
    mixed ^= mixed >> 31U;
    mixed *= 0x94D049BB133111EBULL;
    const std::uint64_t drawn = (mixed ^ (mixed >> 29U)) % 100U;
    // Of a hundred times, how often it does the one and the other.
    using Often = std::pair<RobotAct, std::uint64_t>;
    std::array<Often, 2> often{};
    switch (task) {
        case RobotTask::Machine:
            often = {Often{RobotAct::Using, 55}, Often{RobotAct::Fixing, 15}};
            break;
        case RobotTask::Bench:
            often = {Often{RobotAct::Reaching, 50}, Often{RobotAct::Using, 20}};
            break;
        case RobotTask::Counter:
            often = {Often{RobotAct::Using, 30}, Often{RobotAct::Reaching, 10}};
            break;
        case RobotTask::Bed:
            often = {Often{RobotAct::Reaching, 35}, Often{RobotAct::Using, 15}};
            break;
        case RobotTask::Desk:
            often = {Often{RobotAct::Typing, 80}, Often{RobotAct::Typing, 0}};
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
