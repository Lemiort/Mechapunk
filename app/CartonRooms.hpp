#pragma once

// Which rooms of a building show goods as cartons on their floor, and where:
// makers, customs and courier depots (CartonShelves.hpp has the boxes).
// REQ-329

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "CartonShelves.hpp"
#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// What a building has to show, by room id.
struct StoredGoods {
    std::vector<std::pair<std::uint64_t, sim::StockCounts>> rooms;  // Of all floors: a hall shows its building's.
    std::vector<std::pair<std::uint64_t, std::int64_t>> empties;    // Empty cartons, of the open floor's depots.
    bool operator==(const StoredGoods&) const = default;
};

// The cartons on the floors of `building` with `floor` open. A building with a
// machine hall has the goods of all its makers there, for a factory's rooms are
// cut from the offices before the hall; in any other each room has its own.
// `rooms`: the open floor's (`RoomsOfFloor`); `massing`: for its doors.
[[nodiscard]] CartonLoad CartonsInRooms(const sim::Building& building, const InteriorReplan& replan, std::span<const KitPiece> massing,
                                        std::span<const RoomPlan> rooms, std::uint32_t floor, const StoredGoods& goods);

}  // namespace mechapunk
