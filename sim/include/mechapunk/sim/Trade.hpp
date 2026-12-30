#pragma once

// The goods of the city as saved state: what came in, was used and broke each
// day, by kind of item. The rules that move goods are `TradeRules`
// (sim/src/TradeRules.hpp). See specs/012-goods-and-customs/.
// REQ-322

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Items.hpp"

namespace mechapunk::sim {

struct WorldState;

inline constexpr std::size_t kItemKindCount = static_cast<std::size_t>(ItemKind::Garment) + 1;

// Every way one kind of item came into the city or left it in a day, in units.
// `sold` moves an item to a robot and changes no stock.
struct GoodsCount {
    std::int64_t brought{};     // A newcomer's.
    std::int64_t restocked{};   // Out of nothing at night, until couriers bring goods.
    std::int64_t sold{};
    std::int64_t used{};        // Eaten, drunk, used up.
    std::int64_t broken{};      // Worn out, or taken off for a new part.
    std::int64_t scrapped{};    // Gone with its robot.
    std::int64_t writtenOff{};  // In a room that closed or came down.

    // What the day changed in the city's stock.
    [[nodiscard]] std::int64_t Change() const noexcept {
        return brought + restocked - used - broken - scrapped - writtenOff;
    }
    bool operator==(const GoodsCount&) const = default;
};

struct GoodsBooks {
    std::array<GoodsCount, kItemKindCount> kinds{};
    // Guests of places that serve something: those who got it, and those who
    // found nothing left.
    std::int64_t guestsServed{};
    std::int64_t guestsUnserved{};
    // Robots that left a shop with goods.
    std::int64_t shoppers{};

    [[nodiscard]] GoodsCount& Of(ItemKind kind) { return kinds.at(static_cast<std::size_t>(kind)); }
    [[nodiscard]] const GoodsCount& Of(ItemKind kind) const { return kinds.at(static_cast<std::size_t>(kind)); }
    bool operator==(const GoodsBooks&) const = default;
};

using StockCounts = std::array<std::int64_t, kItemKindCount>;

struct Trade {
    GoodsBooks today;
    GoodsBooks yesterday;
    // Units of each kind when `today` began.
    StockCounts stock{};

    bool operator==(const Trade&) const = default;
};

// Units of each kind in the city, wherever they are.
[[nodiscard]] StockCounts CountStock(const WorldState& state);

// Where the items are, by the place they are in: positions in
// `WorldState::items`, in order. A cache, never saved; `TradeRules` rebuilds it
// when items were added or erased behind its back, which `size` and `last` tell,
// for ids only grow.
struct StockIndex {
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> places;
    std::size_t size{};
    EntityId last;
};

}  // namespace mechapunk::sim
