// Buying and selling homes: transfers, mortgages, inheritance and the nightly
// property market.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"

#include "ConstructionRules.hpp"
#include "EconomyInternal.hpp"

namespace mechapunk::sim {
namespace {

// A dorm bed, or any room of a dormitory: organizations build and own them,
// robots only rent them.
bool IsDormProperty(const RoomRef& apartment) {
    return apartment.room->apartmentClass == ApartmentClass::Dorm ||
           apartment.building->style == BuildingStyle::Dorm ||
           construction::IsDormitorySite(*apartment.building);
}

}  // namespace

void World::Transfer(EntityId apartment, EntityId buyer, std::int64_t price) {
    Room& room = MutableRoom(apartment);
    const EntityId seller = room.owner;
    if (Organization* organization = MutableOrganization(buyer)) {
        PayOrBorrow(*organization, seller, price);
    } else {
        Pay(buyer, seller, price);
    }
    MutableRoom(apartment).owner = buyer;
    state_.today.propertySales += 1;
    state_.today.propertySalesValue += price;
    if (Robot* robot = MutableRobot(buyer)) {
        Emit({.tick = state_.tick, .kind = EventKind::BoughtProperty, .robot = buyer,
              .room = apartment, .credits = price});
        Remember(*robot, MemoryKind::BoughtProperty, {}, apartment);
    }
    if (FindRobot(seller) != nullptr) {
        Emit({.tick = state_.tick, .kind = EventKind::SoldProperty, .robot = seller,
              .room = apartment, .credits = price});
    }
}

void World::Bequeath(Robot& robot) {
    // Its best friend gets everything, or failing that its bank.
    EntityId heir = robot.bank;
    std::int32_t closest = 0;
    for (const Bond& bond : robot.bonds) {
        if ((bond.level == BondLevel::Friend || bond.level == BondLevel::CloseFriend) &&
            bond.affinity > closest && FindRobot(bond.robot) != nullptr) {
            closest = bond.affinity;
            heir = bond.robot;
        }
    }
    // Its savings come out of the bank; debts are paid first, and what
    // cannot be is lost to the lender.
    Withdraw(robot, robot.savings);
    if (const auto found = loanOf_.find(robot.id.value); found != loanOf_.end()) {
        Loan& loan = state_.economy.loans[found->second];
        const std::int64_t paid = std::min(loan.owed, robot.credits);
        Pay(robot.id, loan.lender, paid);
        state_.today.writtenOff += loan.owed - paid;
        loan.owed = 0;
    }
    Pay(robot.id, heir, robot.credits);
    for (Building& building : state_.city.buildings) {
        for (Room& room : building.rooms) {
            if (room.owner == robot.id) {
                room.owner = heir;
            }
        }
    }
    for (Organization& organization : state_.economy.organizations) {
        auto& owners = organization.owners;
        const auto share = std::ranges::find(owners, robot.id, &Share::owner);
        if (share == owners.end()) {
            continue;
        }
        const std::uint32_t shares = share->shares;
        owners.erase(share);
        if (heir == organization.id) {
            continue;  // A bank does not own itself.
        }
        if (const auto existing = std::ranges::find(owners, heir, &Share::owner);
            existing != owners.end()) {
            existing->shares += shares;
        } else {
            owners.push_back({.owner = heir, .shares = shares});
            std::ranges::sort(owners, {}, [](const Share& each) { return each.owner.value; });
        }
    }
    if (Robot* friendRobot = MutableRobot(heir)) {
        Emit({.tick = state_.tick, .kind = EventKind::Inherited, .robot = heir, .otherRobot = robot.id});
        Remember(*friendRobot, MemoryKind::Inherited, robot.id, {});
    }
}

std::int64_t World::ReserveOf(const Organization& organization) const {
    if (organization.kind == OrganizationKind::Bank) {
        std::int64_t held = 0;
        for (const Loan& loan : state_.economy.loans) {
            held += loan.lender == organization.id ? loan.owed : 0;
        }
        for (const Robot& robot : state_.robots) {
            held += robot.bank == organization.id ? robot.savings : 0;
        }
        return static_cast<std::int64_t>(state_.settings.economy.bankFloor) + (held * static_cast<std::int64_t>(state_.settings.economy.bankReservePercent) / 100);
    }
    const auto costs = [](const Books& books) {
        return books.wages + books.supplies + books.upkeep + books.rent + books.taxes;
    };
    return std::max(static_cast<std::int64_t>(state_.settings.economy.corporationFloor),
                    std::max(costs(organization.today), costs(organization.yesterday)));
}

void World::TradeProperty() {
    std::unordered_set<std::uint64_t> lived;
    for (const Robot& robot : state_.robots) {
        lived.insert(robot.apartment.value);
    }
    Organization* trust = MutableOrganization(housing_);
    // A robot owns no dorm: one it inherited, or held from before the rule,
    // goes to the trust tonight at the price a vacant home fetches.
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        if (trust != nullptr && IsDormProperty(apartment) && FindRobot(apartment.room->owner) != nullptr) {
            Transfer(apartment.room->id, housing_,
                     PriceOf(*apartment.room) * static_cast<std::int64_t>(state_.settings.economy.sellPercent) / 100);
        }
    }
    // Robots with apartments nobody lives in sell them to the trust.
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        const Room& room = *apartment.room;
        if (lived.contains(room.id.value) || FindRobot(room.owner) == nullptr ||
            state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.economy.sellVacantPercent) || trust == nullptr) {
            continue;
        }
        Transfer(room.id, housing_, PriceOf(room) * static_cast<std::int64_t>(state_.settings.economy.sellPercent) / 100);
    }
    // Owners who cannot keep up with their bills sell their home and rent
    // it back.
    for (Robot& robot : state_.robots) {
        const auto home = rooms_.Find(robot.apartment);
        if (!home || home->room->owner != robot.id) {
            continue;
        }
        const std::int64_t upkeep = UpkeepOf(*home->room);
        if (upkeep <= 0 || robot.rentOwed < static_cast<std::int64_t>(state_.settings.careers.evictionNights) * upkeep) {
            continue;
        }
        Transfer(robot.apartment, housing_, PriceOf(*home->room) * static_cast<std::int64_t>(state_.settings.economy.sellPercent) / 100);
        Remember(robot, MemoryKind::SoldHome, {}, robot.apartment);
        // The sale pays its debts.
        const std::int64_t bills = std::min(robot.rentOwed, robot.credits);
        Pay(robot.id, utilities_, bills);
        robot.rentOwed -= bills;
        if (const auto found = loanOf_.find(robot.id.value); found != loanOf_.end()) {
            Loan& loan = state_.economy.loans[found->second];
            const std::int64_t repaid = std::min(loan.owed, robot.credits);
            Pay(robot.id, loan.lender, repaid);
            loan.owed -= repaid;
        }
    }
    // Robots with a job and a fifth of the price saved buy their first
    // home with a mortgage: an empty studio or flat of the trust's (never a
    // dorm), and they move in.
    std::unordered_set<std::uint64_t> taken = lived;
    for (Robot& robot : state_.robots) {
        const auto home = rooms_.Find(robot.apartment);
        if (!home || home->room->owner == robot.id || !robot.workspace.IsValid() ||
            robot.activity == RobotActivity::Walking || LoanOf(robot.id) != nullptr ||
            robot.rentOwed > 0 || state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.economy.buyPercent)) {
            continue;
        }
        const std::int64_t means = robot.credits + robot.savings;
        const std::int64_t mortgage = static_cast<std::int64_t>(state_.settings.economy.mortgageShifts) * PayOf(robot);
        // The dearest it can put a fifth down on, keeping a month's bills.
        // Homes of a building a project is raising are not candidates: a
        // habitat site's homes belong to its owner, which is the housing
        // trust, so this loop would otherwise buy a robot into a half-built
        // tower (task D, step D2c3), as `ReviewHomes` and a newcomer's choice
        // of home already skip them.
        const Room* best = nullptr;
        for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
            const Room& room = *apartment.room;
            if (room.owner != housing_ || taken.contains(room.id.value) ||
                Sleeps(room.apartmentClass) != 1 || IsDormProperty(apartment) ||
                RentFor(room) <= RentFor(*home->room) ||
                IsUnderConstruction(state_.projects, apartment.building->id)) {
                continue;
            }
            const std::int64_t price = PriceOf(room);
            const std::int64_t deposit = price * static_cast<std::int64_t>(state_.settings.economy.depositPercent) / 100;
            if (means < deposit + (static_cast<std::int64_t>(state_.settings.economy.buyReserveNights) * UpkeepOf(room)) || price - deposit > mortgage ||
                (best != nullptr && RentFor(room) <= RentFor(*best))) {
                continue;
            }
            best = &room;
        }
        if (best == nullptr) {
            continue;
        }
        const std::int64_t price = PriceOf(*best);
        const std::int64_t own = std::min(means - (static_cast<std::int64_t>(state_.settings.economy.buyReserveNights) * UpkeepOf(*best)), price);
        // A bank lends only what it can spare beyond its reserve, and only
        // while the interest takes no more than a third of the robot's pay.
        const Organization* bank = FindOrganization(robot.bank);
        const std::int64_t mortgageOwed = price - own;
        const std::int64_t nightly =
            mortgageOwed * (state_.economy.policyRate + static_cast<std::int64_t>(state_.settings.economy.bankMargin)) / 10000;
        if (bank == nullptr || bank->credits - mortgageOwed < ReserveOf(*bank) ||
            nightly * 3 > NetPayOf(robot)) {
            continue;
        }
        Withdraw(robot, own - robot.credits);
        Lend(robot.bank, robot.id, price - std::min(own, robot.credits));
        Transfer(best->id, robot.id, price);
        taken.insert(best->id.value);
        robot.apartment = best->id;
        Remember(robot, MemoryKind::MovedUp, {}, best->id);
        if (robot.activity == RobotActivity::Resting) {
            StartWalk(robot, best->id);  // Moving into its own home tonight.
        }
    }
    CountResidents();

    // Robots with savings buy: first the home they rent from the trust,
    // then a let apartment of the trust's to collect its rent - a dorm
    // neither.
    std::vector<EntityId> letByTrust;
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        if (apartment.room->owner == housing_ && lived.contains(apartment.room->id.value) &&
            !IsDormProperty(apartment)) {
            letByTrust.push_back(apartment.room->id);
        }
    }
    for (Robot& robot : state_.robots) {
        if (LoanOf(robot.id) != nullptr || robot.rentOwed > 0 ||
            state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.economy.buyPercent)) {
            continue;
        }
        const auto home = rooms_.Find(robot.apartment);
        const std::int64_t keep = static_cast<std::int64_t>(state_.settings.economy.buyReserveNights) * (home ? RentFor(*home->room) : 0);
        const std::int64_t means = robot.credits + robot.savings;
        EntityId target;
        if (home && home->room->owner == housing_ && !IsDormProperty(*home) &&
            means >= PriceOf(*home->room) + keep) {
            target = robot.apartment;
        } else if (!letByTrust.empty()) {
            const EntityId candidate = letByTrust.at(state_.random.UniformInt(
                0, static_cast<std::uint32_t>(letByTrust.size() - 1)));
            const auto room = rooms_.Find(candidate);
            if (room && room->room->owner == housing_ && means >= PriceOf(*room->room) + keep) {
                target = candidate;
            }
        }
        if (target.IsValid()) {
            const auto room = rooms_.Find(target);
            Withdraw(robot, PriceOf(*room->room) - robot.credits);
            Transfer(target, robot.id, PriceOf(*room->room));
            std::erase(letByTrust, target);
        }
    }
}

}  // namespace mechapunk::sim
