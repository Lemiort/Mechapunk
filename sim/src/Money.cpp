// Accounts and every way money moves: Pay, Lend, Withdraw, PayBill,
// PayOrBorrow, Sell, wages and what robots can afford. The money invariant
// lives here.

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
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"

#include "EconomyInternal.hpp"

namespace mechapunk::sim {
namespace {

}  // namespace

const Organization* World::FindOrganization(EntityId id) const noexcept {
    const auto& organizations = state_.economy.organizations;
    const auto found = std::ranges::lower_bound(organizations, id.value, {},
                                                [](const Organization& each) { return each.id.value; });
    return found != organizations.end() && found->id == id ? &*found : nullptr;
}

Organization* World::MutableOrganization(EntityId id) noexcept {
    return const_cast<Organization*>(std::as_const(*this).FindOrganization(id));
}

Room& World::MutableRoom(EntityId id) {
    const auto room = rooms_.Find(id);
    if (!room) {
        throw std::logic_error("No such room");
    }
    // The index points into state_.city, which this world owns and may
    // change; only the room's owner changes, never what the index keys on.
    return const_cast<Room&>(*room->room);
}

const Loan* World::LoanOf(EntityId borrower) const noexcept {
    const auto found = loanOf_.find(borrower.value);
    return found != loanOf_.end() ? &state_.economy.loans[found->second] : nullptr;
}

std::string_view World::AccountName(EntityId account) const {
    if (const Organization* organization = FindOrganization(account)) {
        return organization->name;
    }
    return NameOf(account);
}

std::int64_t& World::Balance(EntityId account) {
    if (Organization* organization = MutableOrganization(account)) {
        return organization->credits;
    }
    if (Robot* robot = MutableRobot(account)) {
        return robot->credits;
    }
    throw std::logic_error(std::format("No account {}", account.value));
}

Books* World::BooksOf(EntityId account) {
    Organization* organization = MutableOrganization(account);
    return organization != nullptr ? &organization->today : nullptr;
}

void World::Pay(EntityId from, EntityId to, std::int64_t amount) {
    if (amount <= 0 || from == to) {
        return;
    }
    std::int64_t& payer = Balance(from);
    if (payer < amount) {
        throw std::logic_error(std::format("Account {} cannot pay {}", from.value, amount));
    }
    payer -= amount;
    Balance(to) += amount;
}

void World::ChangeMoney(EntityId account, std::int64_t amount, EmissionReason reason) {
    Economy& economy = state_.economy;
    Balance(account) += amount;
    if (amount >= 0) {
        economy.created += amount;
        state_.today.created += amount;
    } else {
        economy.destroyed -= amount;
        state_.today.destroyed -= amount;
    }
    economy.emissions.push_back(
        {.tick = state_.tick, .account = account, .amount = amount, .reason = reason});
    if (economy.emissions.size() > kEmissionLogSize) {
        economy.emissions.erase(economy.emissions.begin());
    }
    Emit({.tick = state_.tick,
          .kind = EventKind::MoneySupplyChanged,
          .credits = amount,
          .account = account,
          .emission = reason});
}

void World::Lend(EntityId lender, EntityId borrower, std::int64_t amount) {
    if (amount <= 0) {
        return;
    }
    Organization* bank = MutableOrganization(lender);
    if (bank == nullptr) {
        throw std::logic_error("Lending without a lender");
    }
    if (bank->kind == OrganizationKind::CentralBank) {
        // Money the city did not have.
        ChangeMoney(lender, amount, EmissionReason::BankRescue);
    } else if (bank->credits - amount < static_cast<std::int64_t>(state_.settings.economy.bankFloor)) {
        Lend(bank->bank, bank->id, amount + static_cast<std::int64_t>(state_.settings.economy.bankFloor) - bank->credits + (amount / 2));
        bank = MutableOrganization(lender);
    }
    Pay(lender, borrower, amount);
    auto& loans = state_.economy.loans;
    if (const auto found = loanOf_.find(borrower.value); found != loanOf_.end()) {
        loans[found->second].owed += amount;
    } else {
        loanOf_[borrower.value] = loans.size();
        loans.push_back({.id = state_.ids.Allocate(),
                         .lender = lender,
                         .borrower = borrower,
                         .owed = amount,
                         .takenAt = state_.tick});
    }
    state_.today.loansTaken += 1;
    state_.today.lent += amount;
}

bool World::MayBorrow(const Robot& robot, std::int64_t amount) const {
    if (!robot.workspace.IsValid() || !robot.bank.IsValid()) {
        return false;
    }
    const Loan* loan = LoanOf(robot.id);
    const std::int64_t owed = loan != nullptr ? loan->owed : 0;
    return owed + amount <= static_cast<std::int64_t>(state_.settings.economy.robotDebtShifts) * WageOf(robot);
}

std::int64_t World::PocketOf(const Robot& robot) const {
    return std::max<std::int64_t>(60, 6 * RentOf(robot));
}

void World::Withdraw(Robot& robot, std::int64_t amount) {
    amount = std::min(amount, robot.savings);
    if (amount <= 0) {
        return;
    }
    Organization* bank = MutableOrganization(robot.bank);
    if (bank->credits - amount < 0) {
        // A run on the bank: the central bank lends it what it lacks.
        Lend(bank->bank, bank->id, amount - bank->credits + static_cast<std::int64_t>(state_.settings.economy.bankFloor));
    }
    robot.savings -= amount;
    Pay(robot.bank, robot.id, amount);
}

std::int64_t World::PayBill(Robot& robot, EntityId to, std::int64_t amount) {
    if (amount <= 0) {
        return 0;
    }
    if (robot.credits < amount) {
        Withdraw(robot, amount - robot.credits);
    }
    if (robot.credits < amount && MayBorrow(robot, amount - robot.credits)) {
        const bool first = LoanOf(robot.id) == nullptr;
        const std::int64_t borrowed = amount - robot.credits;
        Lend(robot.bank, robot.id, borrowed);
        Emit({.tick = state_.tick, .kind = EventKind::Borrowed, .robot = robot.id, .credits = borrowed});
        if (first) {
            Remember(robot, MemoryKind::TookLoan, {}, {});
        }
    }
    const std::int64_t paid = std::min(robot.credits, amount);
    Pay(robot.id, to, paid);
    robot.rentOwed += amount - paid;
    return paid;
}

void World::PayOrBorrow(Organization& payer, EntityId to, std::int64_t amount) {
    if (amount <= 0) {
        return;
    }
    const EntityId id = payer.id;
    // What it owes itself for goods stays (REQ-323).
    const std::int64_t free = std::max<std::int64_t>(0, payer.credits - payer.goodsFund);
    if (free < amount) {
        Lend(payer.bank, id, amount - free);
    }
    Pay(id, to, amount);
}

void World::PaySupplies(Organization& buyer, std::int64_t revenue) {
    std::int64_t percent = 0;
    switch (buyer.sector) {
        case Sector::Venues: percent = state_.economy.supplyPercent; break;
        case Sector::Utilities: percent = static_cast<std::int64_t>(state_.settings.economy.utilitySupplyPercent); break;
        case Sector::Transit: percent = static_cast<std::int64_t>(state_.settings.economy.transitSupplyPercent); break;
        case Sector::Housing: percent = static_cast<std::int64_t>(state_.settings.economy.housingSupplyPercent); break;
        default: return;
    }
    // Goods it bought itself stand for the same share of its supplies.
    // REQ-323
    const std::int64_t due = revenue * percent / 100;
    const std::int64_t bought = std::min(due, buyer.goodsPaid);
    buyer.goodsPaid -= bought;
    const std::int64_t supplies = std::min(buyer.credits, due - bought);
    if (supplies <= 0) {
        return;
    }
    buyer.credits -= supplies;
    buyer.today.supplies += supplies;
    state_.economy.supplyMarket += supplies;
    state_.today.supplies += supplies;
}

std::int64_t World::LuxuryOf(const Robot& robot, std::int64_t price) const {
    if (robot.savings <= static_cast<std::int64_t>(state_.settings.economy.comfortableSavings)) {
        return 0;
    }
    return std::max<std::int64_t>(0, BudgetOf(robot) - robot.spentToday - price) / 4;
}

std::int64_t World::PayOf(const Robot& robot) const {
    const auto job = rooms_.Find(robot.workspace);
    const Organization* employer = job ? FindOrganization(job->room->owner) : nullptr;
    const std::int64_t percent = employer != nullptr ? employer->payPercent : 100;
    return static_cast<std::int64_t>(WageOf(robot)) * percent / 100;
}

std::int64_t World::NetPayOf(const Robot& robot) const {
    const std::int64_t wage = PayOf(robot);
    return wage - (wage * static_cast<std::int64_t>(state_.settings.economy.wageTaxPercent) / 100);
}

std::int64_t World::BudgetOf(const Robot& robot) const {
    // Out of work, a robot lives on City Hall's support.
    const std::int64_t pay =
        robot.workspace.IsValid() ? NetPayOf(robot) * static_cast<std::int64_t>(state_.settings.economy.workDaysPerWeek) / kDaysPerWeek : static_cast<std::int64_t>(state_.settings.economy.benefit);
    const std::int64_t target = static_cast<std::int64_t>(state_.settings.economy.savingsTargetNights) * RentOf(robot);
    const std::int64_t spare = std::max<std::int64_t>(0, robot.savings - target);
    return (pay * static_cast<std::int64_t>(state_.settings.economy.budgetPercent) / 100) + (spare / static_cast<std::int64_t>(state_.settings.economy.savingsSpendDays)) + static_cast<std::int64_t>(state_.settings.economy.baseBudget);
}

void World::Sell(Robot& buyer, EntityId seller, std::int64_t price) {
    const std::int64_t paid = std::min(buyer.credits, price);
    if (paid <= 0) {
        return;
    }
    Pay(buyer.id, seller, paid);
    if (Organization* organization = MutableOrganization(seller)) {
        organization->today.revenue += paid;
        PaySupplies(*organization, paid);
    }
}

void World::PayWage(Robot& robot) {
    const auto workspace = rooms_.Find(robot.workspace);
    Organization* employer = workspace ? MutableOrganization(workspace->room->owner) : nullptr;
    if (employer == nullptr) {
        throw std::logic_error("A workspace without an owner");
    }
    // The employer pays the wage, City Hall's share of it straight to City
    // Hall.
    const std::int64_t wage = PayOf(robot);
    const std::int64_t tax = wage * static_cast<std::int64_t>(state_.settings.economy.wageTaxPercent) / 100;
    employer->today.wages += wage;
    if (IsWarehouse(*workspace->room)) {
        BooksOfWarehouse(state_.trade, workspace->building->id).today.wages += wage;  // REQ-330
    }
    PayOrBorrow(*employer, robot.id, wage - tax);
    PayOrBorrow(*MutableOrganization(employer->id), cityHall_, tax);
    if (Organization* city = MutableOrganization(cityHall_)) {
        city->today.revenue += tax;
    }
    state_.today.wages += wage;
    state_.today.wageTax += tax;
    Emit({.tick = state_.tick,
          .kind = EventKind::ShiftEnded,
          .robot = robot.id,
          .room = robot.workspace,
          .credits = wage - tax});
}

}  // namespace mechapunk::sim
