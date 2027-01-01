#pragma once

// Which unit of its floor's plan each room of a building stands in, what trade
// a unit is fitted out for, and the shelves that stand in a shop. The view
// draws by them and the simulation stocks shops by them, so what a shop holds
// is what its shelves have room for.

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// The plan unit one room of a floor stands in (task S6, step S6f): none
// where the floor holds no unit for it.
struct RoomUnit {
    sim::EntityId room;
    std::optional<std::uint32_t> unit;
};

// The unit each room of `plan`'s floor stands in, in the building's room
// order. A room's saved `unit` is kept when its space fits the room - a home
// unit for an apartment, a shop or an open workspace zone for any other room
// - and no earlier room of the floor holds it already. Every other room - crew
// rooms and site offices save none, and a ground-floor room keeps a stale
// index through the kind changes of `CloseUnit`/`OpenUnit` - takes the floor's next free open zone
// (`WorkspaceZonesOfFloor`'s order), then its next free shop, in room order:
// a workplace's workspaces stand in the zones `WorkspaceRoomsOfFloor` cut
// them from, in order. An apartment takes no unit but its own. No save
// change: everything is read off the saved rooms and the re-plan.
[[nodiscard]] std::vector<RoomUnit> RoomUnitsOf(const sim::Building& building,
                                                const LabFloorPlan& plan);

// Fits the shops and kiosks of a floor out for the business that stands in
// them: shelves for a shop, a bar for a bar, machines for an arcade. An empty
// unit keeps what the plan drew for it. A company's office gets shelves for
// its supplies. The units stay where they are.
// REQ-335
void SetTrades(const sim::Building& building, LabFloorPlan& plan);

// Whether a unit is a supermarket: the hall at the end of a mall's ground
// floor, open to its street.
// REQ-336
[[nodiscard]] bool IsSupermarket(const LabUnit& unit);

// Where a shop's shelves stand in its unit's frame (`FrameOf`), and where
// their fronts look: to the door, away from it, or along the front.
struct ShelfSpot {
    enum class Front : std::uint8_t { Door, Window, East };
    float u{};
    float v{};
    Front front{};
};
// The shelves of a unit fitted out as a shop; none in any other.
// REQ-335
[[nodiscard]] std::vector<ShelfSpot> ShelfSpotsOf(const LabUnit& unit);

// The shelves of every shop of the building, by room, in the rooms' order.
// It reads the building's plan anew: ask once and keep the answer.
// REQ-335
[[nodiscard]] std::vector<std::pair<sim::EntityId, std::int64_t>> ShopShelvesOf(const sim::Building& building);

}  // namespace mechapunk
