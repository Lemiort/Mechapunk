#pragma once

// REQ-297
// Where the neon signs of a building's ground-floor units hang: over the door
// each is left by, clear of the glass under them and of whatever stands out of
// the wall there. Lengths in meters, centred on the lot, y from the ground.

#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

inline constexpr float kShopSignHeight = 0.45F;
inline constexpr float kShopSignDepth = 0.15F;

struct ShopSign {
    sim::EntityId room;
    glm::vec3 base{0.0F};  // The middle of the panel's foot.
    float width{};
    bool onCanopy{false};  // Out on a canopy's edge, which an opened building has not.
    bool overDoor{false};  // Over a door of the unit's own; else in a row along the front.
};

// A sign for every ground-floor room, whatever it holds now: units open and
// close. `params` and `pieces` are those the building is drawn from.
[[nodiscard]] std::vector<ShopSign> ShopSignsOf(const sim::Building& building, const KitParams& params,
                                                std::span<const KitPiece> pieces);

}  // namespace mechapunk
