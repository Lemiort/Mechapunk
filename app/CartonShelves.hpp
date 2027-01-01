#pragma once

// Goods in store are seen as cartons: one standard box for everything, ten
// units of space each, with a label in the colour of what is inside. Here is
// how many cartons a stock fills and where they stand: on a warehouse's racks,
// or on pallets on the floor of a maker's room, of customs or of a depot.
// REQ-329

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "Interior.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// The space in a carton: one body part or garment, or ten small things.
inline constexpr std::int64_t kCartonUnits = 10;
// The cartons a pallet holds, two layers of four, and the pallets of a bay.
inline constexpr std::int64_t kCartonsPerPallet = 8;
inline constexpr std::int64_t kPalletsPerRack = 6;

// The cartons so many units of a kind fill, the last one perhaps in part.
[[nodiscard]] std::int64_t CartonsOf(sim::ItemKind kind, std::int64_t units);

// The things of a kind a full carton holds.
[[nodiscard]] std::int64_t InCarton(sim::ItemKind kind);

// The colour of the label: food, drinks, dishes, tools, weapons, body parts,
// clothes, and the rest.
[[nodiscard]] glm::vec3 LabelColor(sim::ItemKind kind);

// Which things a box stands for, of those of its kind in its place
// (StoredBoxes.hpp): the `number`th box has `units` of them from `first` on.
// REQ-357
struct BoxShare {
    sim::EntityId place;  // None: nobody can select it.
    std::int64_t number{};
    std::int64_t first{};
    std::int64_t units{};
};

struct PlacedCarton {
    glm::vec3 position{0.0F};  // The middle of its bottom, in the pieces' metres.
    float yawDegrees{};
    std::uint32_t floor{};
    std::optional<sim::ItemKind> kind;  // None: empty, without a label.
    // The things in a carton begun, which stands open; none in a closed one.
    // REQ-348
    std::int64_t open{};
    BoxShare share{};
};

// Opens the carton of each kind that is not full, if there is a box for every
// carton of `stock`: the last one nothing stands on.
// REQ-348
void OpenTheBegun(std::vector<PlacedCarton>& cartons, const sim::StockCounts& stock);

// A pallet with cartons on it; the racks' other places are empty.
struct LoadedPallet {
    glm::vec3 top{0.0F};  // The middle of its top.
    float yawDegrees{};
    std::uint32_t floor{};
};

struct PlacedBottle {
    glm::vec3 position{0.0F};  // The middle of its bottom.
    std::uint32_t floor{};
    BoxShare share{};
};

struct CartonLoad {
    std::vector<PlacedCarton> cartons;
    std::vector<LoadedPallet> pallets;
    std::vector<PlacedBottle> bottles;  // On a back bar (ShelfGoods.hpp).
};

// A place in a model's own metres, turned with the model.
[[nodiscard]] glm::vec3 TurnedBy(glm::vec3 local, float yawDegrees);

// The cartons of a stock on the racks among `pieces`, in their order: a kind
// after the other, a pallet holding one kind while there are enough, the lowest pallets first, from
// the loading side. The
// boxes are as many as the stock fills; only when the racks have no room for
// them does each stand for several.
[[nodiscard]] CartonLoad CartonsOn(std::span<const KitPiece> pieces, const sim::StockCounts& stock);

// Where pallets fit on the floor of a room, at most `most`: along its walls
// before its middle, the street side first, clear of the walls, doors and
// furniture among `pieces`, of the first `people` places of the room and of the `way`
// through it. `drawn`: the floor there is, all of it if none is given.
// Lot-centred metres, the floor's top at `y`.
[[nodiscard]] std::vector<LoadedPallet> FloorPallets(const RoomPlan& room, std::size_t people, std::span<const KitPiece> pieces,
                                                     std::span<const NavPoint> way, std::span<const LabRect> drawn, std::uint32_t floor,
                                                     float y, std::size_t most);

// The cartons of a stock on such pallets, each filled before the next is begun;
// a pallet holds one kind while there are enough. Without room for all each box
// stands for several.
[[nodiscard]] CartonLoad CartonsOnFloor(std::span<const LoadedPallet> pallets, const sim::StockCounts& stock);
// So many empty cartons, as far as the pallets hold them.
[[nodiscard]] CartonLoad EmptyCartons(std::span<const LoadedPallet> pallets, std::int64_t count);

// The load as the kit's draws: pallets, boxes and labels.
[[nodiscard]] std::vector<KitDraw> CartonDraws(const CartonLoad& load);

}  // namespace mechapunk
