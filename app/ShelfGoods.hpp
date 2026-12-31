#pragma once

// The goods of a room on its own shelves: cartons on shop shelves, bottles on
// a back bar. Shelves are modelled bare, so what stands on them is what the
// room has (CartonShelves.hpp has the boxes, CartonRooms.hpp the rooms).
// REQ-334

#include <cstdint>
#include <span>
#include <vector>

#include "BuildingKit.hpp"
#include "CartonShelves.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// Where cartons fit on the shop shelves of `floor` standing in `rect`
// (lot-centred metres, as `pieces`): twelve on a shelf, the boards at hand
// first.
[[nodiscard]] std::vector<PlacedCarton> ShelfPlaces(std::span<const KitPiece> pieces, const LabRect& rect, std::uint32_t floor);

// Puts as much of `stock` on the places as they hold and takes it off
// `stock`. When there is more, every kind gets its share of the places.
[[nodiscard]] CartonLoad FillShelves(std::span<const PlacedCarton> places, sim::StockCounts& stock);

// A bottle for each of the stock's on the back bars in `rect`, as far as they
// have room; takes them off `stock`.
[[nodiscard]] CartonLoad FillBackBars(std::span<const KitPiece> pieces, const LabRect& rect, std::uint32_t floor, sim::StockCounts& stock);

}  // namespace mechapunk
