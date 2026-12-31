#pragma once

// The size of a warehouse and what it earns: the racks of its hall say how much
// it holds and how many robots work there, and a company builds the size that
// pays best, if any does.
// REQ-330

#include <cstdint>
#include <optional>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/TradeSettings.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk::sim {

// Units of space on one rack: six pallets of eight cartons of ten.
inline constexpr std::int64_t kUnitsPerRack = 480;

// The racks that stand in the hall of a warehouse on a lot, as the view sets
// them (`Racks` in app/LabInteriorWorkRooms.cpp).
[[nodiscard]] std::uint32_t RacksOfLot(const Lot& lot) noexcept;

// A day's trade a warehouse could do: the units of space it would send out,
// what they cost it, and what is left of its margin on them once they have been
// brought to it.
struct WarehouseMarket {
    std::int64_t units{};
    std::int64_t cost{};
    std::int64_t income{};
};

struct WarehousePlan {
    Lot lot{};
    std::uint32_t places{};  // For its staff.
    std::int64_t profit{};   // Expected, a day.
    std::int64_t stock{};    // What its first goods cost: two days' trade.
};

// Units of space the staff of a warehouse send out in a day.
[[nodiscard]] std::int64_t HandledBy(const GoodsSettings& goods, std::int64_t staff) noexcept;

// What a robot's place at a warehouse costs a day, its days off counted.
[[nodiscard]] std::int64_t PlaceCostOf(std::int64_t workDaysPerWeek) noexcept;

// The size that earns most in this market, the smallest lot of equals; nothing
// when none pays for its building and first goods within
// `construction.paybackNights`.
[[nodiscard]] std::optional<WarehousePlan> BestWarehouse(const WarehouseMarket& market, const GoodsSettings& goods,
                                                         const ConstructionSettings& construction, std::int64_t placeCost);

// The market of a city that has no yesterday yet, by its robots.
[[nodiscard]] WarehouseMarket ExpectedMarket(const GoodsSettings& goods, const DeliverySettings& delivery, std::int64_t robots) noexcept;

// The room in units of space a rack room has: its staff's racks full.
[[nodiscard]] std::int64_t RoomForGoods(const GoodsSettings& goods, const Room& racks) noexcept;

// Shares out the places the racks give over the rooms of a warehouse.
void StaffWarehouse(Building& warehouse, const GoodsSettings& goods);

}  // namespace mechapunk::sim
