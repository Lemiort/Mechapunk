// The business of the warehouses: what each earns, when another one would pay
// and which one closes.
// REQ-330

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Warehouses.hpp"

namespace mechapunk::sim {
namespace {

// Averages run over about a week.
constexpr std::int64_t kWindow = 7;
// Nights a new warehouse has to fill its racks before it is judged.
constexpr std::uint32_t kFirstNights = 14;
// Nights a closing one has to sell what it holds.
constexpr std::uint32_t kLastNights = 30;
// Per cent of the trade past the warehouses that a new one counts on.
constexpr std::int64_t kTradeCounted = 75;

std::int64_t Averaged(std::int64_t average, std::int64_t today) { return ((average * (kWindow - 1)) + today) / kWindow; }

bool HasRacks(const Building& building) { return std::ranges::any_of(building.rooms, IsWarehouse); }

}  // namespace

WarehouseBooks& BooksOfWarehouse(Trade& trade, EntityId building) {
    const auto place = std::ranges::lower_bound(trade.warehouses, building, {}, &WarehouseBooks::building);
    if (place != trade.warehouses.end() && place->building == building) {
        return *place;
    }
    return *trade.warehouses.insert(place, {.building = building});
}

TradeRules::Hands TradeRules::WarehouseHands() const {
    Hands staff;
    for (const RoomRef& each : world_.rooms_.RoomsOfKind(RoomKind::Workspace)) {
        if (IsWarehouse(*each.room)) {
            staff.try_emplace(each.building->id.value, 0);
        }
    }
    if (staff.empty()) {
        return staff;
    }
    for (const Robot& robot : state_.robots) {
        if (const auto job = world_.rooms_.Find(robot.workspace); job && IsWarehouse(*job->room)) {
            ++staff.at(job->building->id.value);
        }
    }
    for (auto& [building, hands] : staff) {
        const auto books = std::ranges::lower_bound(state_.trade.warehouses, EntityId{building}, {}, &WarehouseBooks::building);
        const bool known = books != state_.trade.warehouses.end() && books->building.value == building;
        hands = HandledBy(state_.settings.goods, hands) - (known ? books->today.sent : 0);
    }
    return staff;
}

void TradeRules::ReviewWarehouses() {
    Trade& trade = state_.trade;
    const GoodsSettings& goods = state_.settings.goods;
    // What those that stand could have sent out beside what they did.
    std::int64_t idle = 0;
    for (const auto& [building, hands] : WarehouseHands()) {
        idle += BooksOfWarehouse(trade, EntityId{building}).closing ? 0 : std::max<std::int64_t>(0, hands);
    }
    const auto standing = [&](EntityId id) -> const Building* {
        const auto found = std::ranges::lower_bound(state_.city.buildings, id, {}, &Building::id);
        return found != state_.city.buildings.end() && found->id == id && HasRacks(*found) ? &*found : nullptr;
    };
    std::erase_if(trade.warehouses, [&](const WarehouseBooks& each) { return standing(each.building) == nullptr; });

    bool young = false;
    bool closing = false;
    WarehouseBooks* worst = nullptr;
    for (WarehouseBooks& each : trade.warehouses) {
        each.yesterday = std::exchange(each.today, {});
        each.profitAverage = Averaged(each.profitAverage, each.yesterday.Profit());
        ++each.nights;
        young = young || each.nights < kFirstNights;
        closing = closing || each.closing;
        each.lossNights = each.nights >= kFirstNights && each.profitAverage < 0 ? each.lossNights + 1 : 0;
        if (each.lossNights >= goods.warehouseCloseNights && (worst == nullptr || each.profitAverage < worst->profitAverage)) {
            worst = &each;
        }
    }
    // One at a time: what it sold may save the next.
    if (!closing && worst != nullptr) {
        worst->closing = true;
        worst->nights = 0;
    }
    for (const WarehouseBooks& each : trade.warehouses) {
        const Building& building = *standing(each.building);
        const bool empty = std::ranges::all_of(building.rooms, [&](const Room& room) { return At(room.id).empty(); });
        if (each.closing && (empty || each.nights >= kLastNights)) {
            PullDown(building);
        }
    }

    // What the city bought past its warehouses, as far as they had no hands for it.
    const std::int64_t missed = std::max<std::int64_t>(0, trade.missedUnits - idle);
    const std::int64_t income = trade.missedUnits > 0 ? trade.missedIncome * missed / trade.missedUnits : 0;
    trade.missedUnitsAverage = Averaged(trade.missedUnitsAverage, missed);
    trade.missedIncomeAverage = Averaged(trade.missedIncomeAverage, income);
    trade.missedUnits = trade.missedIncome = 0;
    const std::optional<WarehousePlan> wanted = WarehouseWanted();
    const bool rising = std::ranges::contains(state_.projects, ProjectReason::WarehousePays, &Project::reason);
    trade.warehouseNights = !young && !closing && !rising && wanted && WarehouseOwner(wanted->stock).IsValid() ? trade.warehouseNights + 1 : 0;
}

std::optional<WarehousePlan> TradeRules::WarehouseWanted() const {
    const Trade& trade = state_.trade;
    const std::int64_t load = std::max<std::int64_t>(1, state_.settings.delivery.loadUnits);
    const std::int64_t margin = std::max<std::int64_t>(1, state_.settings.goods.warehouseMarginPercent);
    // With care: not all of that trade will come to it, and couriers that are
    // cheap today will ask the usual again.
    const std::int64_t units = trade.missedUnitsAverage * kTradeCounted / 100;
    const std::int64_t income = trade.missedIncomeAverage * kTradeCounted / 100;
    return BestWarehouse({.units = units,
                          .cost = income * 100 / margin,
                          .income = income - (units * std::max(trade.courierFee, state_.settings.delivery.fee) / load)},
                         state_.settings.goods, state_.settings.construction,
                         PlaceCostOf(static_cast<std::int64_t>(state_.settings.economy.workDaysPerWeek)));
}

EntityId TradeRules::WarehouseOwner(std::int64_t stock) const {
    EntityId richest;
    std::int64_t most = std::max<std::int64_t>(1, stock);
    for (const Organization& each : state_.economy.organizations) {
        if (each.kind != OrganizationKind::Corporation || each.sector != Sector::Industry || !IsOpen(each)) {
            continue;
        }
        // Beyond what keeps its other workplaces going; the first of equals.
        const std::int64_t spare = each.credits - (2 * world_.ReserveOf(each));
        if (spare >= most + (richest.IsValid() ? 1 : 0)) {
            richest = each.id;
            most = spare;
        }
    }
    return richest;
}

void TradeRules::PullDown(const Building& building) {
    const auto place = std::ranges::lower_bound(state_.projects, building.id, {}, &Project::building);
    if (place != state_.projects.end() && place->building == building.id) {
        return;
    }
    const ConstructionSettings& rules = state_.settings.construction;
    state_.projects.insert(place, {.building = building.id,
                                   .owner = std::ranges::find_if(building.rooms, IsWarehouse)->owner,
                                   .daysLeft = static_cast<std::uint32_t>((building.floors + rules.demolishFloorsPerNight - 1) /
                                                                          rules.demolishFloorsPerNight),
                                   .reason = ProjectReason::Redevelopment,
                                   .kind = ProjectKind::Demolish,
                                   .noticeLeft = static_cast<std::uint32_t>(rules.noticeNights)});
}

}  // namespace mechapunk::sim
