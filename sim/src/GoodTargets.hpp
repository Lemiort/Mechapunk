#pragma once

// What a room or a home should hold of which goods (TradeStock.cpp).

#include <cstdint>
#include <string_view>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/TradeSettings.hpp"

namespace mechapunk::sim {

// What is stocked, made and sold: a kind, and for a body part which one (its
// name in the wardrobe's table).
struct Good {
    ItemKind kind{};
    std::string_view design{};

    bool operator==(const Good&) const = default;
};

struct GoodTarget {
    Good good;
    std::int64_t count{};
    // Of a big shop's stock, what it buys at any cost, abroad too; the rest is
    // for money to spare. Of an office's supplies nothing, of anything else all.
    std::int64_t least{count};
};

// The shelves `ItemSettings::shopGoods` of each kind fill.
inline constexpr std::int64_t kShelvesPerStock = 5;

// What a room that is no home should hold, in a fixed order (TradeStock.cpp);
// `shelves` are those that stand in it, if it is a shop (`ShopShelvesOf`).
[[nodiscard]] std::vector<GoodTarget> TargetsOf(const ItemSettings& settings, const Room& room, std::int64_t shelves = 0);
// What a home should hold for its sleepers.
[[nodiscard]] std::vector<GoodTarget> HomeTargetsOf(const ItemSettings& settings, const Room& home);
// The highest price whose fee at customs can be paid too with this much money.
[[nodiscard]] std::int64_t PriceWithin(std::int64_t money, std::int64_t percent);

}  // namespace mechapunk::sim
