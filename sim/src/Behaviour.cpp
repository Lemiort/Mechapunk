// A robot's day: acting when its time comes, arriving, deciding where to go
// next, walking, commuting, and officers' patrols.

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

void World::Act(Robot& robot) {
    switch (robot.activity) {
        case RobotActivity::Resting:
            if (state_.tick >= robot.commuteAt) {
                StartWalk(robot, robot.workspace);
            } else {
                Decide(robot);  // Time off: go out, or stay in a while.
            }
            break;
        case RobotActivity::Walking:
            Arrive(robot);
            break;
        case RobotActivity::Working: {
            const Tick shiftEnd = robot.shiftStartsAt + ShiftOf(robot).lengthMinutes;
            if (state_.tick >= shiftEnd) {
                robot.patrol = EntityId{};
                PayWage(robot);
                EndShift(robot);
                Decide(robot);
                break;
            }
            if (robot.patrol.IsValid()) {
                // Done looking round the venue: back to the station on foot.
                robot.patrol = robot.workspace;
                StartWalk(robot, robot.workspace);
                break;
            }
            Patrol(robot, shiftEnd);
            break;
        }
        case RobotActivity::Visiting:
            --reserved_[robot.location.value];
            --guests_[robot.location.value];
            // What it bought is in its hands as it leaves (task L, step L10).
            if (const auto shop = rooms_.Find(robot.location)) {
                if (shop->room->kind == RoomKind::Shop) {
                    PickUp(robot, HeldItem::Shopping, state_.settings.body);
                } else if (shop->room->kind == RoomKind::BlackMarket) {
                    PickUp(robot, HeldItem::Parcel, state_.settings.body);
                }
            }
            Decide(robot);
            break;
    }
}

void World::Arrive(Robot& robot) {
    const Tick now = state_.tick;
    robot.location = robot.destination;
    robot.destination = EntityId{};
    // The walk that ends here wore the legs, a ride on the metro included (L4).
    if (now > robot.departedAt) {
        auto& legs = Part(robot.body, BodyPart::Legs);
        // A short walk would round to nothing every time, so the part of a
        // hundred minutes it did not use is settled by the robot and the
        // minute, not by a draw: the same wear on average, and no random draw
        // moves.
        const auto worn = (static_cast<std::int64_t>(now - robot.departedAt) *
                               state_.settings.body.legWearPerHundredMinutes +
                           static_cast<std::int64_t>((robot.id.value + now) % 100)) /
                          100;
        legs.condition = static_cast<std::int32_t>(std::max<std::int64_t>(0, legs.condition - worn));
    }
    robot.rideFrom = 0;
    robot.rideVia = 0;
    robot.rideTo = 0;
    robot.boardsAt = 0;
    robot.alightsAt = 0;
    if (robot.patrol.IsValid() && robot.location == robot.patrol) {
        // A patrol leg is over; the officer stays on the clock throughout.
        robot.activity = RobotActivity::Working;
        const Tick shiftEnd = robot.shiftStartsAt + ShiftOf(robot).lengthMinutes;
        if (robot.location == robot.workspace) {
            // Back at the station, until the next hour's patrol.
            robot.patrol = EntityId{};
            robot.nextActionAt = std::min(NextPatrolAt(robot), shiftEnd);
        } else {
            // At the venue: look round for a while, then head back.
            robot.nextActionAt = std::min(now + static_cast<Tick>(state_.settings.crime.patrolStayMinutes), shiftEnd);
        }
        return;
    }
    if (robot.workspace.IsValid() && robot.location == robot.workspace) {
        robot.activity = RobotActivity::Working;
        const auto workplace = rooms_.Find(robot.workspace);
        // The tools of the job are in its hands for the shift (task L, step L10).
        if (workplace && workplace->room->kind == RoomKind::PoliceStation) {
            PickUp(robot, HeldItem::Baton, state_.settings.body);
        } else if (workplace && workplace->room->kind == RoomKind::SiteOffice) {
            PickUp(robot, HeldItem::Tool, state_.settings.body);
        }
        if (workplace && workplace->room->kind == RoomKind::PoliceStation) {
            // An officer wakes every hour to patrol, not only at shift end.
            robot.nextActionAt = std::min(
                NextPatrolAt(robot), robot.shiftStartsAt + ShiftOf(robot).lengthMinutes);
        } else {
            // A late robot still leaves at the regular end of its shift.
            robot.nextActionAt = std::max(
                robot.shiftStartsAt + ShiftOf(robot).lengthMinutes, now);
        }
        const auto late = static_cast<std::uint32_t>(
            now > robot.shiftStartsAt ? now - robot.shiftStartsAt : 0);
        if (late > 0) {
            robot.performance -= static_cast<std::int32_t>(state_.settings.behaviour.latePerformance);
        }
        ScoreArrivalAtWork(robot);
        state_.today.lateArrivals += late > 0 ? 1 : 0;
        Emit({.tick = now,
              .kind = EventKind::ClockedIn,
              .robot = robot.id,
              .room = robot.workspace,
              .minutes = late});
        return;
    }
    if (robot.location == robot.apartment) {
        PutDown(robot, HeldItem::Shopping, HeldItem::Parcel);
        robot.activity = RobotActivity::Resting;
        Emit({.tick = now,
              .kind = EventKind::ArrivedHome,
              .robot = robot.id,
              .room = robot.apartment});
        ScheduleNextCommute(robot);
        return;
    }

    const auto venue = rooms_.Find(robot.location);
    const VenueRules* rules =
        venue ? FindVenueRules(venue->room->kind) : nullptr;
    if (rules == nullptr) {
        throw std::logic_error("Robot arrived at a room it has no business in");
    }
    const std::uint32_t others = GuestsIn(robot.location);
    robot.activity = RobotActivity::Visiting;
    ++guests_[robot.location.value];
    const std::int64_t price = PriceAt(*venue->room);
    ++MutableRoom(venue->room->id).visits;
    const std::int64_t luxury = LuxuryOf(robot, price);
    if (robot.credits < price) {
        Withdraw(robot, price - robot.credits);  // Repairs from savings.
    }
    Sell(robot, venue->room->owner, price);
    robot.spentToday += price;
    state_.today.venueSales += price;
    if (luxury > 0) {
        Withdraw(robot, luxury);
        Sell(robot, venue->room->owner, luxury);
        robot.spentToday += luxury;
        state_.today.venueSales += luxury;
    }
    ++state_.today.visits;
    const Tick surgeryStay = TendBody(robot, *venue->room);
    if (venue->room->kind == RoomKind::BlackMarket &&
        state_.random.UniformInt(1, 100) <= static_cast<std::uint32_t>(state_.settings.behaviour.badPartPercent)) {
        robot.wear = std::min(robot.wear + static_cast<std::int32_t>(state_.settings.behaviour.badPartWear), kMaxWear);
        // A dodgy part's lasting damage caps the head and the torso too.
        CapBody(robot);
        ++state_.today.injuries;
        state_.today.partsLost +=
            HurtBody(robot, static_cast<std::int32_t>(state_.settings.body.badPartDamage), state_.tick) ? 1 : 0;
        Remember(robot, MemoryKind::GotBadPart, {}, robot.location);
    }

    // Stay a while, but leave by closing time and in time to rest.
    const Tick latestLeave = LatestHomeTick(robot) -
                             TravelMinutesFor(robot, robot.location, robot.apartment, false);
    Tick stay = state_.random.UniformInt(rules->minVisitMinutes,
                                         rules->maxVisitMinutes);
    stay = std::min<Tick>(stay, MinutesUntilClose(*rules, MinuteOfDay(now)));
    stay = latestLeave > now ? std::min(stay, latestLeave - now) : 1;
    stay = std::max<Tick>({stay, Tick{1}, surgeryStay});
    robot.nextActionAt = now + stay;
    Emit({.tick = now,
          .kind = EventKind::ArrivedAtVenue,
          .robot = robot.id,
          .room = robot.location,
          .minutes = static_cast<std::uint32_t>(stay),
          .credits = price,
          .others = others});
}

void World::StartWalk(Robot& robot, EntityId destination) {
    Trip trip = PlanTrip(robot.location, destination);
    // A robot walks rather than miss tonight's rent for a fare.
    if (trip.metro && robot.credits - static_cast<std::int64_t>(kMetroFare) <
                          RentOf(robot) + robot.rentOwed) {
        trip = PlanTrip(robot.location, destination, false);
    }
    // The legs set the pace of the walking minutes (step L8).
    trip = ScaledForLegs(trip, WalkFactorPercent(robot.body, state_.settings.body));
    robot.activity = RobotActivity::Walking;
    robot.destination = destination;
    robot.departedAt = state_.tick;
    robot.nextActionAt = state_.tick + trip.minutes;
    std::int64_t fare = 0;
    if (trip.metro) {
        robot.rideFrom = trip.fromStation;
        robot.rideVia = trip.viaStation;
        robot.rideTo = trip.toStation;
        robot.boardsAt = state_.tick + trip.minutesToStation;
        robot.alightsAt = robot.boardsAt + trip.minutesUnderground;
        // A town's metro runs free until its Metro Authority is founded (K12).
        fare = transit_.IsValid() ? std::min<std::int64_t>(kMetroFare, robot.credits) : 0;
        if (fare > 0) {
            Sell(robot, transit_, fare);
        }
        state_.today.fares += fare;
        ++state_.today.metroRides;
    } else {
        robot.rideFrom = 0;
        robot.rideVia = 0;
        robot.rideTo = 0;
        robot.boardsAt = 0;
        robot.alightsAt = 0;
    }
    if (IsGuestTrip(robot, destination)) {
        ++reserved_[destination.value];
    }
    ++state_.today.walks;
    Emit({.tick = state_.tick,
          .kind = EventKind::Departed,
          .robot = robot.id,
          .room = robot.location,
          .otherRoom = destination,
          .minutes = trip.minutes,
          .credits = fare,
          .metro = trip.metro,
          .fromStation = trip.fromStation,
          .viaStation = trip.viaStation,
          .toStation = trip.toStation});
}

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