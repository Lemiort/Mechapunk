// A robot's day: deciding where to go next (`PlanAtHome`), the clock of
// the next commute, and the home and work-hour rules around them.
// Acting (`Act`) and arriving (`Arrive`) are in `Arrivals.cpp`.

#include "mechapunk/sim/World.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "Names.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "WorldInternal.hpp"

namespace mechapunk::sim {

void World::ScheduleNextCommute(Robot& robot) {
    if (!robot.workspace.IsValid()) {
        robot.commuteAt = kNoCommute;  // Out of work: every day is free.
        PlanAtHome(robot);
        return;
    }
    const Tick now = state_.tick;
    Tick lead = TravelMinutesFor(robot, robot.apartment, robot.workspace, false) +
                robot.punctualityMinutes +
                state_.random.UniformInt(0, static_cast<std::uint32_t>(state_.settings.behaviour.maxDailyExtraMinutes));
    // A damaged head leaves later, so it arrives later (task L, step L11).
    const auto late = static_cast<Tick>(
        (kWholePart - Part(robot.body, BodyPart::Head).condition) /
        static_cast<std::int32_t>(state_.settings.body.headLateDivisor));
    lead -= std::min(lead, late);
    // The next working day's shift whose departure time is still ahead.
    const Tick start = NextShiftStart(robot, now + lead);
    robot.shiftStartsAt = start;
    robot.commuteAt = start - lead;
    PlanAtHome(robot);
}

void World::PlanAtHome(Robot& robot) {
    const Tick now = state_.tick;
    robot.nextActionAt = robot.commuteAt;
    const Tick latest =
        robot.commuteAt > kRestMinutes ? robot.commuteAt - kRestMinutes : 0;
    const Tick today = StartOfDay(now);
    Tick outing = 0;
    const std::uint32_t minute = MinuteOfDay(now);
    if (IsDayOff(robot, now) && minute < static_cast<Tick>(state_.settings.behaviour.lastOutingMinute)) {
        // Back home on a free day: out again after a break, but not before
        // the morning.
        const Tick afterBreak =
            now + state_.random.UniformInt(static_cast<std::uint32_t>(state_.settings.behaviour.minHomeBreak), static_cast<std::uint32_t>(state_.settings.behaviour.maxHomeBreak));
        const Tick morning = today + static_cast<Tick>(state_.settings.behaviour.outingEarliestMinute) +
                             state_.random.UniformInt(0, static_cast<std::uint32_t>(state_.settings.behaviour.outingSpreadMinutes));
        outing = std::max(afterBreak, morning);
    } else if (minute >= static_cast<Tick>(state_.settings.behaviour.outingEarliestMinute) && minute < static_cast<Tick>(state_.settings.behaviour.lastOutingMinute)) {
        // Home during the day or evening of a working day: after a break,
        // think again about going out.
        outing = now + state_.random.UniformInt(static_cast<std::uint32_t>(state_.settings.behaviour.minEveningBreak),
                                                static_cast<std::uint32_t>(state_.settings.behaviour.maxEveningBreak));
    } else {
        for (Tick day = 1; day <= kDaysPerWeek; ++day) {
            const Tick start = today + (day * kMinutesPerDay);
            if (IsDayOff(robot, start)) {
                outing = start + static_cast<Tick>(state_.settings.behaviour.outingEarliestMinute) +
                         state_.random.UniformInt(0, static_cast<std::uint32_t>(state_.settings.behaviour.outingSpreadMinutes));
                break;
            }
        }
    }
    if (outing > now && outing + static_cast<Tick>(state_.settings.behaviour.minOutingMinutes) <= latest &&
        outing < robot.nextActionAt) {
        robot.nextActionAt = outing;
    }
}

bool World::IsDayOff(const Robot& robot, Tick tick) noexcept {
    return !robot.workspace.IsValid() ||
           ((robot.daysOff >> DayOfWeek(tick)) & 1U) != 0;
}

Tick World::NextShiftStart(const Robot& robot, Tick after) const {
    Tick start = StartOfDay(after) + ShiftOf(robot).startMinute;
    // At most a week ahead: validation guarantees a working day.
    while (start <= after || IsDayOff(robot, start)) {
        start += kMinutesPerDay;
    }
    return start;
}

Tick World::MaxCommuteLead(const Robot& robot) {
    return TravelMinutesFor(robot, robot.apartment, robot.workspace, false) +
           robot.punctualityMinutes + static_cast<std::uint32_t>(state_.settings.behaviour.maxDailyExtraMinutes);
}

Tick World::LatestHomeTick(const Robot& robot) {
    const Tick now = state_.tick;
    // Home by the end of every night, workday or not.
    Tick bedtime = StartOfDay(now) + kBedtimeMinute;
    if (bedtime <= now) {
        bedtime += kMinutesPerDay;
    }
    if (!robot.workspace.IsValid()) {
        return bedtime;
    }
    // A full rest before the next working day's shift.
    const Tick lead = MaxCommuteLead(robot);
    const Tick nextShift = NextShiftStart(robot, now + lead);
    const Tick margin = lead + kRestMinutes;
    const Tick beforeWork = nextShift > margin ? nextShift - margin : 0;
    return std::min(beforeWork, bedtime);
}

}  // namespace mechapunk::sim