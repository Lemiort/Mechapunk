// Where robots live: eviction of robots far behind on rent, moving up when
// they have saved, and friends moving in together. Moved out of Careers.cpp
// to make room (task L, step L5).
#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/World.hpp"

#include "ConstructionRules.hpp"
#include "FreeHomes.hpp"

namespace mechapunk::sim {

void World::ReviewHomes() {
    std::unordered_set<std::uint64_t> taken;
    for (const Robot& robot : state_.robots) {
        taken.insert(robot.apartment.value);
    }
    // A home in a building a project is still raising is not free: its floors
    // are going up, so no robot moves into it until the project is done (task D,
    // step D2c).
    // REQ-274
    std::vector<HomeOffer> offers;
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        const Room& room = *apartment.room;
        if (!IsUnderConstruction(state_.projects, apartment.building->id)) {
            offers.push_back({.room = room.id,
                              .rent = RentFor(room),
                              .sleeps = room.capacity,
                              .dorm = construction::IsDorm(apartment),
                              .free = !taken.contains(room.id.value)});
        }
    }
    FreeHomes freeHomes(std::move(offers));
    const auto move = [&](Robot& robot, EntityId to) {
        // The old home is free only when no flatmate still lives in it: a
        // shared flat a flatmate leaves (an eviction, say) stays taken, or the
        // next friends to share would be sent into it as a third.
        const bool flatmate = std::ranges::any_of(state_.robots, [&](const Robot& other) {
            return other.id != robot.id && other.apartment == robot.apartment;
        });
        if (!flatmate) {
            freeHomes.GiveBack(robot.apartment);
        }
        freeHomes.Take(to);
        robot.apartment = to;
        if (robot.activity == RobotActivity::Resting) {
            StartWalk(robot, to);  // Moving out tonight.
        }
    };

    for (Robot& robot : state_.robots) {
        // A robot on its way somewhere moves another night.
        if (robot.activity == RobotActivity::Walking) {
            continue;
        }
        const std::int64_t rent = RentOf(robot);
        const auto home = rooms_.Find(robot.apartment);
        // Owners behind on upkeep sell instead; see TradeProperty.
        const bool owns = home && home->room->owner == robot.id;
        if (!owns && rent > 0 && robot.rentOwed >= static_cast<std::int64_t>(state_.settings.careers.evictionNights) * rent) {
            // Out to the cheapest place there is; the debt is written off.
            const auto cheapest = freeHomes.Cheapest();
            if (cheapest) {
                const EntityId old = robot.apartment;
                state_.today.writtenOff += robot.rentOwed;
                robot.rentOwed = 0;
                move(robot, *cheapest);
                Remember(robot, MemoryKind::Evicted, {}, old);
            }
            continue;
        }
        // Robots hate dorms: one in a dorm bed looks for an apartment every
        // night, whatever it has saved. Flatmates stay together; otherwise
        // moving up is for robots living alone, now and then, once saved up.
        const bool inDorm = home && construction::IsDorm(*home);
        if (!inDorm && ResidentsOf(robot.apartment) > 1) {
            continue;
        }
        const std::int64_t means = robot.credits + robot.savings;
        if (!inDorm &&
            (means < static_cast<std::int64_t>(state_.settings.careers.moveUpSavings) ||
             state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.careers.moveUpPercent))) {
            continue;
        }
        // The priciest apartment it can afford for a while, never a dorm. An
        // owner sells its home to the trust and buys the new one.
        const std::int64_t homeRent = home ? RentFor(*home->room) : 0;
        const std::int64_t sale = owns ? PriceOf(*home->room) * static_cast<std::int64_t>(state_.settings.economy.sellPercent) / 100 : 0;
        // A home to buy costs its price and must leave the upkeep affordable;
        // both follow its rent.
        const std::int64_t nights = state_.settings.careers.affordNights;
        const auto nicer = freeHomes.Dearest(
            homeRent, owns ? MostRent(means + sale, state_.settings.economy.priceNights + nights)
                           : MostRent(means, nights));
        if (nicer) {
            if (owns) {
                const EntityId old = robot.apartment;
                Transfer(old, housing_, sale);
                const auto room = rooms_.Find(*nicer);
                if (room->room->owner != robot.id) {
                    Withdraw(robot, PriceOf(*room->room) - robot.credits);
                    Transfer(*nicer, robot.id, PriceOf(*room->room));
                }
            }
            move(robot, *nicer);
            Remember(robot, MemoryKind::MovedUp, {}, *nicer);
        }
    }

    // Friends who rent move in together, into a flat with a bedroom each,
    // when each can afford their share for a while: from homes of their own,
    // or from dorm beds, however many sleep there.
    for (Robot& robot : state_.robots) {
        if (robot.activity == RobotActivity::Walking ||
            state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.careers.shareHomePercent)) {
            continue;
        }
        const auto home = rooms_.Find(robot.apartment);
        if (!home || home->room->owner == robot.id || (ResidentsOf(robot.apartment) > 1 && !construction::IsDorm(*home))) {
            continue;
        }
        // Its closest friend who rents and lives alone.
        Robot* mate = nullptr;
        std::int32_t closest = 0;
        for (const Bond& bond : robot.bonds) {
            if (bond.level != BondLevel::Friend && bond.level != BondLevel::CloseFriend) {
                continue;
            }
            Robot* other = MutableRobot(bond.robot);
            if (other == nullptr || other->activity == RobotActivity::Walking ||
                bond.affinity <= closest) {
                continue;
            }
            const auto theirs = rooms_.Find(other->apartment);
            if (!theirs || theirs->room->owner == other->id ||
                (ResidentsOf(other->apartment) > 1 && !construction::IsDorm(*theirs))) {
                continue;
            }
            closest = bond.affinity;
            mate = other;
        }
        if (mate == nullptr) {
            continue;
        }
        const std::int64_t means = std::min(robot.credits + robot.savings, mate->credits + mate->savings);
        const auto shared =
            freeHomes.DearestToShare(MostRent(means, state_.settings.careers.shareAffordNights));
        if (!shared) {
            continue;
        }
        move(robot, *shared);
        move(*mate, *shared);
        Remember(robot, MemoryKind::MovedInTogether, mate->id, *shared);
        Remember(*mate, MemoryKind::MovedInTogether, robot.id, *shared);
        CountResidents();
    }
    CountResidents();

}

}  // namespace mechapunk::sim
