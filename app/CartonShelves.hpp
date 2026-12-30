#pragma once

// Goods in store are seen as cartons: one standard box for everything, ten
// units of space each, with a label in the colour of what is inside. Here is
// how many cartons a stock fills and where they stand on a warehouse's racks.
// REQ-329

#include <cstdint>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Trade.hpp"

namespace mechapunk {

// The space in a carton: one body part or garment, or ten small things.
inline constexpr std::int64_t kCartonUnits = 10;
// The cartons a pallet holds, two layers of four, and the pallets of a bay.
inline constexpr std::int64_t kCartonsPerPallet = 8;
inline constexpr std::int64_t kPalletsPerRack = 6;

// The cartons so many units of a kind fill, the last one perhaps in part.
[[nodiscard]] std::int64_t CartonsOf(sim::ItemKind kind, std::int64_t units);

// The colour of the label: food, drinks, dishes, tools, weapons, body parts,
// clothes, and the rest.
[[nodiscard]] glm::vec3 LabelColor(sim::ItemKind kind);

struct PlacedCarton {
    glm::vec3 position{0.0F};  // The middle of its bottom, in the pieces' metres.
    float yawDegrees{};
    std::uint32_t floor{};
    sim::ItemKind kind{};
};

// A pallet with cartons on it; the racks' other places are empty.
struct LoadedPallet {
    glm::vec3 top{0.0F};  // The middle of its top.
    float yawDegrees{};
    std::uint32_t floor{};
};

struct CartonLoad {
    std::vector<PlacedCarton> cartons;
    std::vector<LoadedPallet> pallets;
};

// The cartons of a stock on the racks among `pieces`, in their order: a kind
// after the other, a pallet holding one kind, the lowest pallets first, from
// the loading side. The
// boxes are as many as the stock fills; only when the racks have no room for
// them does each stand for several.
[[nodiscard]] CartonLoad CartonsOn(std::span<const KitPiece> pieces, const sim::StockCounts& stock);

// The load as the kit's draws: pallets, boxes and labels.
[[nodiscard]] std::vector<KitDraw> CartonDraws(const CartonLoad& load);

}  // namespace mechapunk
