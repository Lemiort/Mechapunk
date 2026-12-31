#pragma once

// What a warehouse takes in and pays out.
// REQ-330

#include <cstdint>

#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

struct Trade;

// A day of a warehouse: what it was paid, what of that is above what its goods
// cost, what its staff earned, what couriers got for bringing goods, and the
// units of space it sold.
// REQ-330
struct WarehouseDay {
    std::int64_t sales{};
    std::int64_t income{};
    std::int64_t wages{};
    std::int64_t fees{};
    std::int64_t sent{};

    [[nodiscard]] std::int64_t Profit() const { return income - wages - fees; }
    bool operator==(const WarehouseDay&) const = default;
};

// The books of a warehouse, by its building.
// REQ-330
struct WarehouseBooks {
    EntityId building;
    WarehouseDay today;
    WarehouseDay yesterday;
    // The day's profit over about a week.
    std::int64_t profitAverage{};
    // Since it opened, or since it began to close.
    std::uint32_t nights{};
    std::uint32_t lossNights{};
    // It sells what it has, buys nothing and is then built over.
    bool closing{};

    bool operator==(const WarehouseBooks&) const = default;
};

// The books of a warehouse, new ones if it has none.
[[nodiscard]] WarehouseBooks& BooksOfWarehouse(Trade& trade, EntityId building);

}  // namespace mechapunk::sim
