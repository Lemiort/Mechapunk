// REQ-305
#include "CivicOffices.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {

constexpr std::uint32_t kClerksStart = 8 * 60;
constexpr std::uint32_t kClerksMinutes = 8 * 60;

}  // namespace

std::vector<ClerkOffice> ClerkOffices(const City& city, const CivicSettings& settings,
                                      std::size_t population) {
    std::vector<ClerkOffice> offices;
    const Building* hall = city.centre ? city.FindBuilding(city.centre->cityHall) : nullptr;
    if (hall == nullptr) {
        return offices;
    }
    std::uint64_t wanted = std::max(static_cast<std::uint64_t>(settings.minClerks),
                                    population / static_cast<std::uint64_t>(settings.robotsPerClerk));
    for (const Room& room : hall->rooms) {
        if (!IsClerksRoom(room.kind)) {
            continue;
        }
        const auto places = static_cast<std::uint32_t>(std::min<std::uint64_t>(wanted, room.capacity));
        offices.push_back({.room = &room, .places = places});
        wanted -= places;
    }
    return offices;
}

bool SetClerkShift(City& city, const CivicSettings& settings) {
    const auto hall = std::ranges::find_if(city.buildings, [&](const Building& building) {
        return city.centre && building.id == city.centre->cityHall;
    });
    if (hall == city.buildings.end()) {
        return false;
    }
    const Shift before = hall->shift;
    hall->shift = {.startMinute = kClerksStart,
                   .lengthMinutes = kClerksMinutes,
                   .wage = static_cast<std::uint32_t>(settings.clerkWage)};
    return before.startMinute != hall->shift.startMinute || before.lengthMinutes != hall->shift.lengthMinutes ||
           before.wage != hall->shift.wage;
}

// Before the night's hiring: the pay as the settings have it, and the clerks
// above the places let go, the last by id first. Nobody in the office or on
// the way to it is: a later night sees to them.
void World::ReviewClerks() {
    if (SetClerkShift(state_.city, state_.settings.civic)) {
        ++cityVersion_;  // The view shows the pay.
    }
    std::unordered_map<std::uint64_t, std::uint32_t> left;
    for (const ClerkOffice& office : ClerkOffices(state_.city, state_.settings.civic, state_.robots.size())) {
        left[office.room->id.value] = office.places;
    }
    for (Robot& robot : state_.robots) {
        const auto office = left.find(robot.workspace.value);
        if (office == left.end()) {
            continue;
        }
        if (office->second > 0) {
            --office->second;
            continue;
        }
        if (robot.location == robot.workspace || robot.destination == robot.workspace) {
            continue;
        }
        const EntityId lost = robot.workspace;
        robot.workspace = {};
        robot.jobLevel = 0;
        robot.performance = 0;
        robot.commuteAt = kNoCommute;
        Remember(robot, MemoryKind::LostJob, {}, lost);
        if (robot.activity == RobotActivity::Resting) {
            PlanAtHome(robot);
        }
    }
    // REQ-309
    for (Newcomer& newcomer : state_.expected) {
        const auto office = left.find(newcomer.robot.workspace.value);
        if (office == left.end()) {
            continue;
        }
        if (office->second > 0) {
            --office->second;
        } else {
            newcomer.robot.workspace = {};
        }
    }
}

}  // namespace mechapunk::sim
