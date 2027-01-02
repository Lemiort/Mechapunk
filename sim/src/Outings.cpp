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

// What a robot's body adds to its liking for a venue: a treatment ward for
// surgery or a new part, a clinic to have a part fitted, the black market for a
// used one, an outpatient ward for tired limbs.
std::int64_t BodyUrge(RoomKind kind, bool wardWork, bool fitting, bool usedPart, bool tiredLimbs, std::int64_t urge) {
    const bool wanted = (kind == RoomKind::Ward && wardWork) || (kind == RoomKind::Clinic && fitting) ||
                        (kind == RoomKind::BlackMarket && usedPart) ||
                        (kind == RoomKind::RepairWard && tiredLimbs);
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

// A robot's whim for a venue on one outing, 0 to `most`: mixed from the
// outing's one draw and the venue, so that venues nobody needs to weigh can be
// passed over and the others' whims stay what they were (SplitMix64).
// REQ-337
std::int64_t Whim(std::uint32_t whims, EntityId venue, std::int64_t most) {
    std::uint64_t mixed = (static_cast<std::uint64_t>(whims) << 32U) ^ venue.value;
    mixed += 0x9e3779b97f4a7c15ULL;
    mixed = (mixed ^ (mixed >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27U)) * 0x94d049bb133111ebULL;
    mixed ^= mixed >> 31U;
    return static_cast<std::int64_t>(mixed % static_cast<std::uint64_t>(most + 1));
}

}  // namespace

void World::Decide(Robot& robot) {
    // Where this outing may go at all: on a gang outing, the venues round one
    // gang's turf (`GangOuting`, in Gangs.cpp); empty means the whole city,
    // as it always was.
    const std::vector<EntityId> gangOuting = GangOuting(robot);
    const EntityId best = ChooseOuting(robot, gangOuting, state_.random.NextU32());
    if (best == robot.location) {
        PlanAtHome(robot);  // Already home and staying in.
        return;
    }
    StartWalk(robot, best);
}

EntityId World::ChooseOuting(const Robot& robot, const std::vector<EntityId>& within, std::uint32_t whims,
                             bool weighEveryVenue) {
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
    // Legs that are lost carry a robot to a hospital or a clinic and nowhere
    // else (task L, step L8); legs too broken to walk far keep it off the venues the metro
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
        return std::ranges::any_of(kLimbs, [&](BodyPart part) {
            return Part(robot.body, part).lost && (venue.kind == RoomKind::Ward || !trade.Keeps(robot, part)) && trade.HasPart(venue, robot, part);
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
    const BehaviourSettings& behaviour = state_.settings.behaviour;
    const std::vector<Company> company = CompanyOf(robot);
    std::int64_t bestCompany = 0;
    for (const Company& friends : company) {
        bestCompany = std::max(bestCompany, friends.pull);
    }
    // Lost, and with none to replace it in its keeping; and with one.
    // REQ-370
    bool lostPart = false;
    bool carriesPart = false;
    for (const BodyPart part : kLimbs) {
        if (Part(robot.body, part).lost) {
            (trade.Keeps(robot, part) ? carriesPart : lostPart) = true;
        }
    }
    for (const RoomKind kind : PlacesToVisit()) {
        if (crawling && kind != RoomKind::Ward && kind != RoomKind::Clinic) {
            continue;
        }
        // A clinic does nothing but fit parts.
        if (kind == RoomKind::Clinic && !carriesPart && !(lostPart && means >= bodyRules.reservePartPrice)) {
            continue;
        }
        // Nothing to carry shopping or a parcel in, until it has been home.
        // A part goes in no hand.
        if (handsFull && (kind == RoomKind::Shop || (kind == RoomKind::BlackMarket && !lostPart))) {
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
        const bool needsRepair = kind == RoomKind::Clinic ||
                                 (kind == RoomKind::Ward && lostPart && means >= rules.price + bodyRules.newPartPrice) ||
                                 (IsWard(kind) &&
                                  robot.needs.condition < static_cast<std::int32_t>(state_.settings.behaviour.repairUrgentCondition));
        const std::vector<RoomRef>& venues = rooms_.RoomsOfKind(kind);
        const std::vector<TripEnd>& ends = VenueEnds(kind);
        // REQ-090
        const auto periods = static_cast<std::int32_t>(
            (rules.minVisitMinutes + rules.maxVisitMinutes) / 2 /
            kScoringPeriod);
        // What every venue of the kind has alike.
        const std::int64_t alike =
            (kind == RoomKind::Ward ? robot.wear / behaviour.wearPerWardPoint : 0) -
            (kind == hereKind ? behaviour.sameKindPenalty : 0);
        // What the best venue of the kind could score next door, for nothing,
        // as full of guests as makes a difference and with all it might have
        // for this robot. Less the way there, it is more than a venue can
        // reach; one that cannot win by it needs no weighing.
        // REQ-337
        const std::int64_t ceiling =
            Relief(robot.needs, VisitEffects(kind, rules, static_cast<std::uint32_t>(rules.socialGuestCap)), periods) +
            alike +
            BodyUrge(kind, wantsSurgery || (means >= bodyRules.newPartPrice && lostPart), carriesPart || lostPart,
                     means >= bodyRules.usedPartPrice && lostPart, worstLimb <= bodyRules.slowLegsCondition,
                     bodyRules.bodyUrge) +
            ((kind == RoomKind::Shop ? homeWant : customsWant) * state_.settings.items.shoppingUrge / 100);
        for (std::size_t place = 0; place != venues.size(); ++place) {
            const TripEnd& venueEnd = ends[place];
            const std::int64_t reach =
                ceiling - (behaviour.walkCostPerMinute *
                           LeastMinutes(hereEnd, venueEnd, fromHere[venueEnd.corner], legs));
            if (!weighEveryVenue && reach + bestCompany + behaviour.maxWhim <= bestScore) {
                continue;
            }
            const Room& room = *venues[place].room;
            const std::int64_t liking = CompanyAt(company, room.id) + Whim(whims, room.id, behaviour.maxWhim);
            // A gang outing only goes to the neighbourhood it was drawn to.
            if (!within.empty() &&
                !std::binary_search(within.cbegin(), within.cend(),
                                    room.id)) {
                continue;
            }
            const std::int64_t price = PriceOfVisit(rules, room.pricePercent);
            if (!weighEveryVenue && reach + liking - (behaviour.priceCostPerCredit * price) <= bestScore) {
                continue;
            }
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
            if (kind == RoomKind::Clinic && !trade.ClinicPart(room, robot, means - price)) {
                continue;
            }
            NeedEffects effects = VisitEffects(kind, rules, GuestsIn(room.id));
            const bool serves = trade.CanServe(room);
            if (!serves) {
                effects = UnservedEffects(effects, state_.settings.items.outOfStockPercent);
            }
            const std::int64_t score =
                Relief(robot.needs, effects, periods) -
                (behaviour.walkCostPerMinute * walk) -
                (behaviour.priceCostPerCredit * price) +
                alike +
                liking +
                BodyUrge(kind,
                         kind == RoomKind::Ward &&
                             ((wantsSurgery && trade.HasPart(room, robot, BodyPart::Torso)) ||
                              (means >= bodyRules.newPartPrice && hasLostPart(room))),
                         kind == RoomKind::Clinic,
                         kind == RoomKind::BlackMarket && means >= bodyRules.usedPartPrice && hasLostPart(room),
                         worstLimb <= bodyRules.slowLegsCondition, bodyRules.bodyUrge) +
                ((kind == RoomKind::Shop && serves ? homeWant : customsWant) * state_.settings.items.shoppingUrge / 100);
            if (score > bestScore) {
                bestScore = score;
                best = room.id;
            }
        }
    }
    return best;
}

}  // namespace mechapunk::sim
