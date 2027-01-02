// A robot's arrival: acting when its time comes (`Act`) and what a
// walk's end does (`Arrive`). Moved out of `Behaviour.cpp` for task P,
// step P0: the shop and black-market pick-ups are in `Act`'s `Visiting`
// case and the items in hand are handled in `Arrive`; P4 changes both.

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

#include "TradeRules.hpp"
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
            if (TradeRules(*this).Courier(robot)) {
                break;  // REQ-325
            }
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
            TipPerformer(robot);
            robot.unserved = false;
            // What it bought there is in its hands as it leaves (task L, step
            // L10); a shop's goods are in its bag already.
            if (const auto shop = rooms_.Find(robot.location);
                shop && shop->room->kind == RoomKind::BlackMarket) {
                PickUp(robot, HeldItem::Parcel, state_.settings.body);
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
        // REQ-059
        const auto worn = (static_cast<std::int64_t>(now - robot.departedAt) *
                               state_.settings.body.legWearPerHundredMinutes +
                           static_cast<std::int64_t>((robot.id.value + now) % 100)) /
                          100;
        legs.condition = static_cast<std::int32_t>(std::max<std::int64_t>(0, legs.condition - worn));
    }
    // The route is the steps of the walk that just ended: nobody follows a
    // finished trip, and a robot not walking must not be read as one (step
    // O3b makes validation refuse a robot that keeps a route it is done with).
    const EntityId origin = robot.route.empty() ? EntityId{} : robot.route.front().room;
    ReleaseRoute(robot.route);
    robot.route.clear();
    if (robot.patrol.IsValid() && robot.location == robot.patrol) {
        // A patrol leg is over; the officer stays on the clock throughout.
        robot.activity = RobotActivity::Working;
        if (TradeRules(*this).IsCourier(robot)) {
            // It loads or unloads before it goes on. REQ-325
            robot.nextActionAt = now + static_cast<Tick>(state_.settings.delivery.handlingMinutes);
            return;
        }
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
        } else if (workplace && workplace->room->kind == RoomKind::CourierDepot) {
            robot.nextActionAt = std::max(robot.shiftStartsAt, now + 1);  // REQ-325
        } else {
            // A late robot still leaves at the regular end of its shift.
            robot.nextActionAt = std::max(
                robot.shiftStartsAt + ShiftOf(robot).lengthMinutes, now);
        }
        const auto late = static_cast<std::uint32_t>(
            now > robot.shiftStartsAt ? now - robot.shiftStartsAt : 0);
        if (late > 0) {
            robot.performance -= static_cast<std::int32_t>(state_.settings.behaviour.latePerformance);
            // REQ-085
            // A walk that took longer than its estimate - a full train, a
            // wait for a car - teaches the robot to leave a minute earlier
            // from now on (task O, step O8).
            if (origin.IsValid() && now - robot.departedAt > TravelMinutesFor(robot, origin, robot.workspace, false) &&
                robot.punctualityMinutes < static_cast<std::uint32_t>(state_.settings.population.maxPunctuality)) {
                ++robot.punctualityMinutes;
            }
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
        TradeRules(*this).ComeHome(robot);  // REQ-322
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
    // Nothing served, nothing charged; a shop's price is that of the goods.
    // REQ-322
    std::int64_t price = PriceAt(*venue->room);
    std::int64_t imports = 0;
    if (venue->room->kind == RoomKind::Shop) {
        const TradeRules::Basket basket = TradeRules(*this).FillBag(robot, *venue->room);
        price = basket.price;
        robot.unserved = !basket.served;
    } else if (venue->room->kind == RoomKind::Customs) {
        // REQ-323
        const TradeRules::Basket basket = TradeRules(*this).BuyAbroad(robot, *venue->room);
        imports = basket.price;  // Paid there: customs is no business.
        robot.unserved = !basket.served;
    } else if (venue->room->kind == RoomKind::Clinic &&
               !TradeRules(*this).ClinicPart(*venue->room, robot, robot.credits + robot.savings - price)) {
        price = 0;  // Another was faster: nothing to fit. REQ-370
        robot.unserved = true;
    } else if (!TradeRules(*this).Serve(*venue->room)) {
        price = 0;
        robot.unserved = true;
    }
    ++MutableRoom(venue->room->id).visits;
    const std::int64_t luxury = price > 0 ? LuxuryOf(robot, price) : 0;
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
          .credits = price + imports,
          .others = others});
}

}  // namespace mechapunk::sim
