#pragma once

// The books of the city's goods: what came in, was sold, used and broke in a
// day, by kind of item, and what trade paid.
// REQ-322

#include <array>
#include <cstddef>
#include <cstdint>

#include "mechapunk/sim/Items.hpp"

namespace mechapunk::sim {

inline constexpr std::size_t kItemKindCount = static_cast<std::size_t>(ItemKind::Garment) + 1;

// Every way one kind of item came into the city or left it in a day, in units.
// `sold` moves an item to a robot and changes no stock.
struct GoodsCount {
    std::int64_t brought{};     // A newcomer's.
    std::int64_t made{};        // Finished by a maker (REQ-324).
    std::int64_t imported{};    // Bought at customs (REQ-323).
    std::int64_t delivered{};   // Carried from a room to its buyer: no change of stock.
    std::int64_t exported{};    // Sold abroad (REQ-326).
    std::int64_t sold{};
    std::int64_t used{};        // Eaten, drunk, used up.
    std::int64_t broken{};      // Worn out, or taken off for a new part.
    std::int64_t scrapped{};    // Gone with its robot.
    std::int64_t writtenOff{};  // In a room that closed or came down.

    // What the day changed in the city's stock.
    [[nodiscard]] std::int64_t Change() const noexcept {
        return brought + made + imported - exported - used - broken - scrapped - writtenOff;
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
    // Robots that left customs with goods; what imports cost all their buyers,
    // and the fees City Hall took on them.
    // REQ-323
    std::int64_t importers{};
    std::int64_t importCost{};
    std::int64_t customsFees{};
    // What makers were paid for their goods.
    // REQ-324
    std::int64_t makerIncome{};
    // Deliveries that arrived, those of them within `delivery.lateHours` of
    // their order, and what courier companies were paid for them.
    // REQ-325
    std::int64_t deliveries{};
    std::int64_t deliveriesInTime{};
    std::int64_t courierFees{};
    // What the train paid for goods sold abroad.
    // REQ-326
    std::int64_t exportIncome{};

    [[nodiscard]] GoodsCount& Of(ItemKind kind) { return kinds.at(static_cast<std::size_t>(kind)); }
    [[nodiscard]] const GoodsCount& Of(ItemKind kind) const { return kinds.at(static_cast<std::size_t>(kind)); }
    bool operator==(const GoodsBooks&) const = default;
};

}  // namespace mechapunk::sim
