// REQ-305
#include "CivicOffices.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

#include "Openings.hpp"
#include "mechapunk/sim/GameTime.hpp"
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

// After the night's hiring: customs or a courier depot is shut on a day all its
// robots are off, so the last of them by id takes the two days on which the
// fewest others are.
// REQ-323, REQ-325
void World::SpreadDaysOff() {
    struct Staff {
        std::array<std::uint32_t, kDaysPerWeek> off{};
        std::uint32_t robots{};
        Robot* last{};
    };
    std::map<std::uint64_t, Staff> rooms;
    for (const RoomKind kind : std::array{RoomKind::Customs, RoomKind::CourierDepot}) {
        for (const RoomRef& each : rooms_.RoomsOfKind(kind)) {
            rooms[each.room->id.value] = {};
        }
    }
    for (Robot& robot : state_.robots) {
        const auto found = rooms.find(robot.workspace.value);
        if (found == rooms.end()) {
            continue;
        }
        Staff& staff = found->second;
        ++staff.robots;
        staff.last = &robot;
        for (std::uint32_t day = 0; day != kDaysPerWeek; ++day) {
            staff.off.at(day) += (robot.daysOff >> day) & 1U;
        }
    }
    for (auto& [id, staff] : rooms) {
        if (staff.robots < kStaffForEveryDay || !std::ranges::contains(staff.off, staff.robots)) {
            continue;
        }
        Robot& last = *staff.last;
        for (std::uint32_t day = 0; day != kDaysPerWeek; ++day) {
            staff.off.at(day) -= (last.daysOff >> day) & 1U;
        }
        const auto others = [&](std::uint32_t day) {
            return staff.off.at(day) + staff.off.at((day + 1) % kDaysPerWeek);
        };
        std::uint32_t best = 0;
        for (std::uint32_t day = 1; day != kDaysPerWeek; ++day) {
            best = others(day) < others(best) ? day : best;
        }
        last.daysOff = static_cast<std::uint8_t>((1U << best) | (1U << ((best + 1) % kDaysPerWeek)));
        if (last.activity == RobotActivity::Resting) {
            ScheduleNextCommute(last);
        }
    }
}

}  // namespace mechapunk::sim
