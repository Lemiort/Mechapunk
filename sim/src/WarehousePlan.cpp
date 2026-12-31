// How big a warehouse is and what it would earn. See Warehouses.hpp.
// REQ-330

#include "mechapunk/sim/Warehouses.hpp"

#include <algorithm>
#include <tuple>

#include "CityWorkplaceTypes.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk::sim {
namespace {

constexpr std::int64_t kFloors = 2;
constexpr std::int64_t kStockDays = 2;

// What a robot uses in a day in units of space, times 100, and what a unit
// costs, times 100: measured in cities of 10,000 robots.
constexpr std::int64_t kUnitsPer100Robots = 110;
constexpr std::int64_t kPricePer100Units = 350;

}  // namespace

std::uint32_t RacksOfLot(const Lot& lot) noexcept {
    // In centimetres: the hall inside its walls (60) and behind the truck yard
    // (18 m), less the ways along its sides.
    constexpr std::uint32_t kAcross = 60 + 160 + 270;
    constexpr std::uint32_t kAlong = 1860 + 160 + 220;
    if (lot.width * 100 < kAcross || lot.depth * 100 < kAlong) {
        return 0;
    }
    // Every tenth column is a cross aisle, the row at the doors is the loading
    // side, and racks stand back to back.
    const std::uint32_t columns = ((lot.width * 100 - kAcross) / 272) + 1;
    const std::uint32_t rows = (lot.depth * 100 - kAlong) / 540;
    return (columns - (columns / 10)) * rows * 2;
}

std::int64_t HandledBy(const GoodsSettings& goods, std::int64_t staff) noexcept { return staff * goods.warehouseUnitsPerWorker; }

std::int64_t PlaceCostOf(std::int64_t workDaysPerWeek) noexcept {
    const auto type = std::ranges::find(city_build::kWorkplaceTypes, "Warehouse", &city_build::WorkplaceType::name);
    return static_cast<std::int64_t>(type->shift.wage) * workDaysPerWeek / 7;
}

std::int64_t RoomForGoods(const GoodsSettings& goods, const Room& racks) noexcept {
    return static_cast<std::int64_t>(racks.capacity) * goods.racksPerWorker * kUnitsPerRack;
}

std::optional<WarehousePlan> BestWarehouse(const WarehouseMarket& market, const GoodsSettings& goods,
                                           const ConstructionSettings& construction, std::int64_t placeCost) {
    if (market.units <= 0 || market.income <= 0) {
        return std::nullopt;
    }
    const StyleRules& rules = RulesOf(LabStyle::Warehouse);
    std::optional<WarehousePlan> best;
    const auto rank = [](const WarehousePlan& plan) {
        return std::tuple{-plan.profit, plan.lot.width * plan.lot.depth, plan.lot.width};
    };
    for (int width = rules.minWidth; width <= rules.maxWidth; ++width) {
        for (int depth = rules.minDepth; depth <= rules.maxDepth; ++depth) {
            WarehousePlan plan{.lot = {.width = static_cast<std::uint32_t>(width), .depth = static_cast<std::uint32_t>(depth)}};
            plan.places = RacksOfLot(plan.lot) / static_cast<std::uint32_t>(goods.racksPerWorker);
            if (plan.places == 0) {
                continue;
            }
            const std::int64_t sent = std::min(market.units, HandledBy(goods, plan.places));
            plan.stock = kStockDays * market.cost * sent / market.units;
            plan.profit = (market.income * sent / market.units) - (plan.places * placeCost);
            if (!best || rank(plan) < rank(*best)) {
                best = plan;
            }
        }
    }
    if (!best || best->profit <= 0 ||
        best->profit * construction.paybackNights < (kFloors * construction.siteSuppliesNight) + best->stock) {
        return std::nullopt;
    }
    return best;
}

WarehouseMarket ExpectedMarket(const GoodsSettings& goods, const DeliverySettings& delivery, std::int64_t robots) noexcept {
    const std::int64_t units = robots * kUnitsPer100Robots / 100;
    return {.units = units,
            .cost = units * kPricePer100Units / 100,
            .income = (units * kPricePer100Units * goods.warehouseMarginPercent / 10000) -
                      (units * delivery.fee / std::max<std::int64_t>(1, delivery.loadUnits))};
}

void StaffWarehouse(Building& warehouse, const GoodsSettings& goods) {
    const std::uint32_t places =
        RacksOfLot({.width = warehouse.lotWidth, .depth = warehouse.lotDepth}) / static_cast<std::uint32_t>(goods.racksPerWorker);
    const auto rooms = static_cast<std::uint32_t>(warehouse.rooms.size());
    for (std::uint32_t index = 0; index < rooms; ++index) {
        warehouse.rooms[index].capacity = std::max(1U, (places / rooms) + (index < places % rooms ? 1 : 0));
    }
}

}  // namespace mechapunk::sim
