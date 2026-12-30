// Where a robot goes in its time off: scoring every venue it could visit by
// what the visit would relieve, what it costs in walking and money, and the
// company there. Moved out of Behaviour.cpp to make room (task L, step L10).
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "TradeRules.hpp"
#include "WorldInternal.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {

// What a robot's body adds to its liking for a venue: a clinic for surgery or
// a new part, the black market for a used one, a repair shop for tired limbs.
std::int64_t BodyUrge(RoomKind kind, bool clinicWork, bool usedPart, bool tiredLimbs, std::int64_t urge) {
    const bool wanted = (kind == RoomKind::Clinic && clinicWork) ||
                        (kind == RoomKind::BlackMarket && usedPart) ||
                        (kind == RoomKind::RepairShop && tiredLimbs);
    return wanted ? urge : 0;
}

// How much a need wants attention: grows with the square of what is
// missing, from 0 when full to 1000 when empty.
std::int64_t Urgency(std::int32_t need) {
    const std::int64_t missing = Needs::kMax - std::clamp(need, 0, Needs::kMax);
    return (missing * missing) / Needs::kMax;
}

// How much `periods` of ten minutes with `effects` would relieve a robot's
// needs. Gains stop counting once a need is full, so a fast charger is not
// worth more than a full battery.
std::int64_t Relief(const Needs& needs, const NeedEffects& effects,
                    std::int32_t periods) {
    const auto relief = [&](std::int32_t need, std::int32_t effect) {
        const std::int32_t after =
            std::clamp(need + (std::max(effect, 0) * periods), 0, Needs::kMax);
        return Urgency(need) - Urgency(after);
    };
    return relief(needs.charge, effects.charge) +
           relief(needs.condition, effects.condition) +
           relief(needs.social, effects.social) +
           relief(needs.fun, effects.fun);
}

}  // namespace

void World::Decide(Robot& robot) {
    const Tick now = state_.tick;
    const Tick latestHome = LatestHomeTick(robot);
    const RoomRef here = KnownRoom(robot.location);
    const RoomRef home = KnownRoom(robot.apartment);
    // Every venue is weighed from the same two places, so what depends on them
    // alone is worked out once: their ends of the trips, the meters from both
    // to every corner, and what the robot's legs make of a walk.
    // REQ-276
    const TripEnd hereEnd = EndOf(here);
    const TripEnd homeEnd = EndOf(home);
    const std::vector<std::uint32_t>& fromHere = routes_.DistancesFrom(NodeId{hereEnd.corner});
    const std::vector<std::uint32_t>& fromHome = routes_.DistancesFrom(NodeId{homeEnd.corner});
    const Legs legs(robot.body, state_.settings.body);
    const std::uint32_t walkHome =
        legs.Minutes(PlanTrip(hereEnd, homeEnd, fromHere[homeEnd.corner]), false);
    // Legs that are lost carry a robot to a clinic and nowhere else (task L,
    // step L8); legs too broken to walk far keep it off the venues the metro
    // does not reach.
    const bool crawling = Part(robot.body, BodyPart::Legs).lost;
    const bool handsFull = FreeHands(robot, state_.settings.body) == 0;
    // What its body would get from a venue (task L, step L12): a new torso, a
    // part to replace a lost one, or a mend for hands and legs that are going.
    const BodySettings& bodyRules = state_.settings.body;
    const std::int64_t means = robot.credits + robot.savings;
    // REQ-322
    TradeRules trade(*this);
    const std::int64_t homeWant = trade.HomeWant(robot);
    const auto hasLostPart = [&](const Room& venue) {
        return std::ranges::any_of(std::array{BodyPart::Legs, BodyPart::LeftHand, BodyPart::RightHand},
                                   [&](BodyPart part) {
                                       return Part(robot.body, part).lost && trade.HasPart(venue, robot, part);
                                   });
    };
    const bool wantsSurgery = robot.wear > bodyRules.surgeryWear && means >= bodyRules.surgeryPrice;
    std::int32_t worstLimb = kWholePart;
    for (const BodyPart part : {BodyPart::LeftHand, BodyPart::RightHand, BodyPart::Legs}) {
        if (!Part(robot.body, part).lost) {
            worstLimb = std::min(worstLimb, Part(robot.body, part).condition);
        }
    }

    std::int64_t bestScore =
        static_cast<std::int64_t>(state_.settings.behaviour.homeComfort) + Relief(robot.needs, kResting, static_cast<std::int32_t>(state_.settings.behaviour.homePeriods));
    if (now + walkHome + static_cast<Tick>(state_.settings.behaviour.bedtimeWindow) >= latestHome) {
        bestScore += static_cast<std::int64_t>(state_.settings.behaviour.bedtimeUrge);
    }
    EntityId best = robot.apartment;

    // Keep enough for tonight's rent, anything already owed, a fare home,
    // and something toward paying back a loan.
    const Loan* loan = LoanOf(robot.id);
    const std::int64_t reserve =
        RentOf(robot) + robot.rentOwed + static_cast<std::int64_t>(kMetroFare) +
        (loan != nullptr ? std::min(loan->owed, PocketOf(robot)) : 0);
    const std::int64_t budget = BudgetOf(robot);
    const RoomKind hereKind = here.room->kind;
    // Where this outing may go at all: on a gang outing, the venues round one
    // gang's turf (`GangOuting`, in Gangs.cpp); empty means the whole city,
    // as it always was.
    const std::vector<EntityId> gangOuting = GangOuting(robot);
    for (const RoomKind kind : PlacesToVisit()) {
        if (crawling && kind != RoomKind::Clinic) {
            continue;
        }
        // Nothing to carry shopping or a parcel in, until it has been home.
        if (handsFull && (kind == RoomKind::Shop || kind == RoomKind::BlackMarket)) {
            continue;
        }
        // One goes to customs for what no shop has, and for nothing else.
        // REQ-323
        const std::int64_t customsWant = kind == RoomKind::Customs && !handsFull ? trade.CustomsWant(robot) : 0;
        if (kind == RoomKind::Customs && customsWant == 0) {
            continue;
        }
        const VenueRules& rules = *FindVenueRules(kind);
        // Within what it can pay, and what it means to spend today. A worn
        // robot pays for repairs out of its savings, budget or not.
        const bool needsRepair = (kind == RoomKind::Clinic || kind == RoomKind::RepairShop) &&
                                 robot.needs.condition < static_cast<std::int32_t>(state_.settings.behaviour.repairUrgentCondition);
        const std::vector<RoomRef>& venues = rooms_.RoomsOfKind(kind);
        const std::vector<TripEnd>& ends = VenueEnds(kind);
        for (std::size_t place = 0; place != venues.size(); ++place) {
            const Room& room = *venues[place].room;
            const TripEnd& venueEnd = ends[place];
            // A gang outing only goes to the neighbourhood it was drawn to.
            if (!gangOuting.empty() &&
                !std::binary_search(gangOuting.cbegin(), gangOuting.cend(),
                                    room.id)) {
                continue;
            }
            const std::int64_t price = PriceAt(room);
            // What costs nothing is open to those who have nothing.
            // REQ-311
            if (price > 0 &&
                (needsRepair ? robot.credits + robot.savings - price < reserve
                             : (robot.credits - price < reserve ||
                                robot.spentToday + price > budget))) {
                continue;
            }
            // Leaving a venue means going somewhere else, and nobody goes
            // out to the venue it works at.
            if (room.id == robot.location || room.id == robot.workspace) {
                continue;
            }
            const std::uint32_t walk =
                legs.Minutes(PlanTrip(hereEnd, venueEnd, fromHere[venueEnd.corner]), true);
            if (walk == kCannotTravel) {
                continue;
            }
            const Tick arrival = now + walk;
            const std::uint32_t arrivalMinute = MinuteOfDay(arrival);
            // Whether it is open comes first: the way home takes longer to plan.
            // REQ-272
            if (!IsOpen(rules, arrivalMinute) ||
                MinutesUntilClose(rules, arrivalMinute) < rules.minVisitMinutes) {
                continue;
            }
            const Tick walkBack =
                legs.Minutes(PlanTrip(venueEnd, homeEnd, fromHome[venueEnd.corner]), false);
            if (arrival + rules.minVisitMinutes + walkBack > latestHome) {
                continue;
            }
            // Asked last of all, for these are looked up in tables.
            if (reserved_[room.id.value] >= room.capacity) {
                continue;
            }
            NeedEffects effects = VisitEffects(kind, rules, GuestsIn(room.id));
            const bool serves = trade.CanServe(room);
            if (!serves) {
                effects = UnservedEffects(effects, state_.settings.items.outOfStockPercent);
            }
            // REQ-090
            const auto periods = static_cast<std::int32_t>(
                (rules.minVisitMinutes + rules.maxVisitMinutes) / 2 /
                kScoringPeriod);
            const std::int64_t score =
                Relief(robot.needs, effects, periods) -
                (static_cast<std::int64_t>(state_.settings.behaviour.walkCostPerMinute) * walk) -
                (static_cast<std::int64_t>(state_.settings.behaviour.priceCostPerCredit) * price) -
                (kind == hereKind ? static_cast<std::int64_t>(state_.settings.behaviour.sameKindPenalty) : 0) +
                (kind == RoomKind::Clinic ? robot.wear / static_cast<std::int64_t>(state_.settings.behaviour.wearPerClinicPoint) : 0) +
                CompanyAt(robot, room.id) +
                BodyUrge(kind,
                         kind == RoomKind::Clinic &&
                             ((wantsSurgery && trade.HasPart(room, robot, BodyPart::Torso)) ||
                              (means >= bodyRules.newPartPrice && hasLostPart(room))),
                         kind == RoomKind::BlackMarket && means >= bodyRules.usedPartPrice && hasLostPart(room),
                         worstLimb <= bodyRules.slowLegsCondition, bodyRules.bodyUrge) +
                ((kind == RoomKind::Shop && serves ? homeWant : customsWant) * state_.settings.items.shoppingUrge / 100) +
                state_.random.UniformInt(0, static_cast<std::uint32_t>(state_.settings.behaviour.maxWhim));
            if (score > bestScore) {
                bestScore = score;
                best = room.id;
            }
        }
    }
    if (best == robot.location) {
        PlanAtHome(robot);  // Already home and staying in.
        return;
    }
    StartWalk(robot, best);
}

}  // namespace mechapunk::sim
