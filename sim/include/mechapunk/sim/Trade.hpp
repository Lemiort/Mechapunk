#pragma once

// The goods of the city as saved state: what came in, was used and broke each
// day, by kind of item. The rules that move goods are `TradeRules`
// (sim/src/TradeRules.hpp). See specs/012-goods-and-customs/.
// REQ-322

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/GoodsBooks.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/WarehouseBooks.hpp"

namespace mechapunk::sim {

struct WorldState;
struct SimSettings;
struct DeliverySettings;
struct Room;

using StockCounts = std::array<std::int64_t, kItemKindCount>;

// A maker's work: a foundry's, an assembly line's or a factory's room.
// REQ-324
struct Batch {
    EntityId room;
    // What it makes now, for a body part its design, and how many at once; 0
    // units: nothing, its storage is full or it has just begun.
    ItemKind kind{};
    std::string design;
    std::int64_t units{};
    // Work done on them, in minutes of a robot.
    std::int64_t minutesDone{};
    // Units finished since midnight.
    std::int64_t madeToday{};

    bool operator==(const Batch&) const = default;
};

enum class DeliveryState : std::uint8_t {
    Waiting,     // For a courier. The goods are promised: nobody else gets them.
    Collecting,  // A courier walks to them.
    Carrying,    // They are in its hands.
};

// Goods on their way from one room to another.
// REQ-325
struct Delivery {
    EntityId id;
    Tick orderedAt{};
    ItemKind kind{};
    std::string design;
    Quality quality{};
    std::int64_t count{};
    EntityId from;
    EntityId to;
    EntityId seller;
    EntityId buyer;
    // For all of them, paid on arrival; 0 between rooms of one owner, for what
    // customs was paid already, for exports, and on the way back.
    std::int64_t price{};
    DeliveryState state{DeliveryState::Waiting};
    EntityId courier;
    // Not taken by the buyer: on the way back to where it came from.
    bool returned{};

    bool operator==(const Delivery&) const = default;
};

// A finished day in the statistics: all kinds together.
// REQ-327
struct GoodsDay {
    GoodsCount all;
    std::int64_t stock{};  // When the day ended.
    std::int64_t guestsServed{};
    std::int64_t guestsUnserved{};
    std::int64_t shoppers{};
    std::int64_t importers{};
    std::int64_t importCost{};  // With the fees.
    std::int64_t customsFees{};
    std::int64_t exportIncome{};
    std::int64_t makerIncome{};
    std::int64_t deliveries{};
    std::int64_t deliveriesInTime{};
    std::int64_t courierFees{};

    bool operator==(const GoodsDay&) const = default;
};
// `stock`: what there was of each kind when the day of these books ended.
[[nodiscard]] GoodsDay DayOf(const GoodsBooks& books, const StockCounts& stock);

struct Trade {
    GoodsBooks today;
    GoodsBooks yesterday;
    // Units of each kind when `today` began.
    StockCounts stock{};
    // What the rooms of the city, homes apart, should have had of each kind when
    // `today` began, and how much of that was there: neither what another room
    // has too much of nor a part in another style stands for it.
    // REQ-327
    StockCounts wanted{};
    StockCounts ready{};
    // What customs has to sell. It is not the city's until it is bought.
    // REQ-323
    StockCounts customs{};
    // One a maker that has worked, by room id.
    // REQ-324
    std::vector<Batch> batches;
    // By id, which is the order they were made in and are served in.
    // REQ-325
    std::vector<Delivery> deliveries;
    std::uint64_t nextDelivery{1};
    // What a delivery costs its buyer: follows what the couriers' work costs.
    std::int64_t courierFee{};
    // Nights in a row on which too many deliveries had waited too long.
    std::int64_t lateNights{};
    // By building.
    // REQ-330
    std::vector<WarehouseBooks> warehouses;
    // What rooms ordered from makers today for want of a warehouse: units of
    // space, and what a warehouse would have asked above the price; and the same
    // over about a week, less what the standing ones had hands for.
    std::int64_t missedUnits{};
    std::int64_t missedIncome{};
    std::int64_t missedUnitsAverage{};
    std::int64_t missedIncomeAverage{};
    // Nights in a row on which another warehouse would have paid.
    std::int64_t warehouseNights{};

    bool operator==(const Trade&) const = default;
};

// Units of each kind in the city, wherever they are.
[[nodiscard]] StockCounts CountStock(const WorldState& state);

// What customs keeps of a kind at most: what a day's trains bring. Nothing of
// what it never sells.
// REQ-323
[[nodiscard]] std::int64_t ShelfOf(const SimSettings& settings, ItemKind kind);
// City Hall's fee on imports of this price.
[[nodiscard]] std::int64_t FeeOn(std::int64_t price, std::int64_t percent);

// Whether a room makes goods: a workspace of a foundry, an assembly line or a
// factory.
// REQ-324
[[nodiscard]] bool MakesGoods(const Room& room);
// Minutes of a robot's work a unit of a kind takes before `workPercent`; 0 for
// what is never made.
[[nodiscard]] std::int64_t WorkOf(ItemKind kind);
// Minutes of work the units of a batch take, at least one.
[[nodiscard]] std::int64_t WorkOf(const SimSettings& settings, const Batch& batch);

// The tool of the work done in a room, if it needs one; it keeps one a place.
[[nodiscard]] std::optional<ItemKind> ToolOf(const Room& room);
// A company's office: it keeps supplies for its staff.
[[nodiscard]] bool IsOffice(const Room& room);

// Whether a room is a warehouse: a workspace of pallet racks.
// REQ-325
[[nodiscard]] bool IsWarehouse(const Room& room);
// The space a unit takes in a storage and in a courier's hands: 1, or 10 for
// what does not stack.
[[nodiscard]] std::int64_t SpaceOf(ItemKind kind);

// The courier depots a city of so many robots starts with, and the places in
// each of them.
[[nodiscard]] std::int64_t DepotsFor(const DeliverySettings& settings, std::int64_t robots);
[[nodiscard]] std::uint32_t PlacesOfDepot(const DeliverySettings& settings, std::int64_t robots, std::int64_t depots);

// Where the items are, by the place they are in: positions in
// `WorldState::items`, in order. A cache, never saved; `TradeRules` rebuilds it
// when items were added or erased behind its back, which `size` and `last` tell,
// for ids only grow.
struct StockIndex {
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> places;
    std::size_t size{};
    EntityId last;
    // Whether customs had a clerk at the counter when it was first asked in
    // this minute.
    // REQ-323
    std::optional<Tick> clerkTick;
    bool clerk{};
    // The shelves of the shops of a building, by its id, and a hash of all they
    // were read from.
    // REQ-335
    struct Shelves {
        std::uint64_t read{};
        std::vector<std::pair<EntityId, std::int64_t>> shops;
    };
    std::unordered_map<std::uint64_t, Shelves> shelves;
};

}  // namespace mechapunk::sim
