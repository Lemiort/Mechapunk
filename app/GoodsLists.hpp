#pragma once

// What lies in a room or is carried by a robot, as rows for the inspector.
// REQ-322

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Trade.hpp"

namespace mechapunk {

// Like things in one row.
struct GoodsRow {
    std::string name;          // "Plate", "Fine plate", a body part's design.
    std::int64_t count{};
    std::int32_t condition{};  // Of the most worn of them, 0 to 1000.
    // The workspace that made the newest of them and when; none for what came
    // from abroad or was always there.
    // REQ-324
    sim::EntityId maker;
    sim::Tick madeAt{};
};

// The things in `items` a robot does not wear, by kind, then quality, then
// design; those of one row are counted together.
[[nodiscard]] std::vector<GoodsRow> GoodsRows(std::span<const sim::Item> items);

// What a maker is at: "40 meals, 35% done"; between batches, whether it has no
// room for more.
// REQ-324
[[nodiscard]] std::string BatchText(const sim::Batch& batch, const sim::SimSettings& settings);

// What the page of a warehouse's room says of its size and its business.
// REQ-330
[[nodiscard]] std::vector<std::string> WarehouseLines(const sim::WarehouseBooks& books, const sim::Room& room, const sim::GoodsSettings& goods);

// A kind of goods customs sells: what a buyer pays for one, the fee in it, and
// how many are left. Sold out kinds are listed, those it never has are not.
// REQ-323
struct CustomsRow {
    std::string name;
    std::int64_t count{};
    std::int64_t price{};
    std::int64_t fee{};
};
[[nodiscard]] std::vector<CustomsRow> CustomsRows(const sim::StockCounts& shelf, const sim::SimSettings& settings);

// A kind of goods in the statistics: what a day did to it, what there is, and
// how much of what the city's rooms should have is there.
// REQ-327
struct KindRow {
    std::string name;
    std::int64_t made{};
    std::int64_t imported{};
    std::int64_t gone{};  // Used up or broken.
    std::int64_t exported{};
    std::int64_t stock{};
    std::optional<std::int64_t> readyPercent;  // None if no room wants any.
    bool isShort{};                            // Less than half of it.
};
// The shortest first; kinds that no room wants and nobody had are left out.
[[nodiscard]] std::vector<KindRow> KindRows(const sim::Trade& trade);

// A delivery on the page of a room or a courier.
// The things of a box: `units` of all that `stored` has, from the `first` on.
// Fewer when the store has no more.
// REQ-357
[[nodiscard]] std::vector<sim::Item> ThingsIn(std::span<const sim::Item> stored, std::int64_t first, std::int64_t units);

// REQ-325
struct DeliveryRow {
    std::string what;   // "12 x meal"
    std::string state;  // "waits for a courier"
    sim::EntityId from;
    sim::EntityId to;
    sim::EntityId courier;  // None while it waits.
};
// The ones on their way first, then those that wait, the oldest first.
[[nodiscard]] std::vector<DeliveryRow> DeliveryRows(std::span<const sim::Delivery> deliveries);

// How full a courier's backpack is, from the things on the robot.
// REQ-328
[[nodiscard]] std::string BackpackText(std::span<const sim::Item> goods, std::int64_t loadUnits);

}  // namespace mechapunk
