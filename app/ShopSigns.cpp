// REQ-297
// See ShopSigns.hpp.

#include "ShopSigns.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "PlanWays.hpp"

namespace mechapunk {
namespace {

constexpr float kWidest = 3.0F;
constexpr float kNarrowest = 1.0F;
constexpr float kGap = 0.15F;       // Between signs, and between a sign and the portal.
constexpr float kSameDoor = 0.1F;
constexpr float kRowInset = 5.0F;   // The row of signs starts this far in from the front's west end.

}  // namespace

std::vector<ShopSign> ShopSignsOf(const sim::Building& building, const KitParams& params,
                                  std::span<const KitPiece> pieces) {
    std::vector<ShopSign> signs;
    const InteriorReplan replan = ReplanInterior(building, {}, false);
    if (replan.floorRead.empty()) {
        return signs;
    }
    const float halfLot = static_cast<float>(params.lotWidth) * 0.5F;
    // On the edge of the floor above: a glass front runs up to it.
    const float foot = params.floorHeight + 0.01F;
    for (const RoomPlan& room : RoomsOfFloor(building, replan, 0)) {
        const std::vector<NavPoint> way = WayOutOf(replan, 0, room, std::numeric_limits<std::size_t>::max());
        const bool leaves = !way.empty() && way.back().outside;
        signs.push_back({.room = room.room, .base = {leaves ? way.back().position.x : 0.0F, foot, 0.0F},
                         .overDoor = leaves});
    }
    const auto portal = std::ranges::find(pieces, Ornament::Portal, &KitPiece::ornament);
    const bool hasPortal = portal != pieces.end();
    // A door several units share is none's own, nor is the one in the portal.
    std::vector<float> doors;
    for (const ShopSign& sign : signs) {
        if (sign.overDoor) {
            doors.push_back(sign.base.x);
        }
    }
    const float span = (2.0F * halfLot) - kRowInset;
    const float share = span / static_cast<float>(std::max<std::size_t>(signs.size(), 1));
    for (std::size_t index = 0; index < signs.size(); ++index) {
        ShopSign& sign = signs[index];
        const float at = sign.base.x;
        const auto here = [at](float door) { return std::abs(door - at) < kSameDoor; };
        sign.overDoor = sign.overDoor && std::ranges::count_if(doors, here) == 1 &&
                        !(hasPortal && portal->minimum.x < at && at < portal->maximum.x);
        float half = kWidest * 0.5F;
        if (sign.overDoor) {
            half = std::min(half, halfLot - std::abs(at));
            for (const float door : doors) {
                if (!here(door)) {
                    half = std::min(half, (std::abs(door - at) - kGap) * 0.5F);
                }
            }
        } else {
            sign.base.x = kRowInset - halfLot + (share * (static_cast<float>(index) + 0.5F));
            half = std::min(half, (share - 1.0F) * 0.5F);
        }
        if (hasPortal) {
            // Beside the portal, not across it.
            const float middle = (portal->minimum.x + portal->maximum.x) * 0.5F;
            const float edge = ((portal->maximum.x - portal->minimum.x) * 0.5F) + kGap;
            half = std::min(half, std::max(std::abs(sign.base.x - middle) - edge, kNarrowest * 0.5F));
        }
        half = std::max(half, kNarrowest * 0.5F);
        sign.width = 2.0F * half;
        // Before whatever stands out of the wall at its height: a slab's edge,
        // a pillar, a canopy.
        float face = -std::numeric_limits<float>::max();
        for (const KitPiece& piece : pieces) {
            if (piece.minimum.x < sign.base.x + half && piece.maximum.x > sign.base.x - half &&
                piece.minimum.y < foot + kShopSignHeight && piece.maximum.y > foot) {
                face = std::max(face, piece.maximum.z);
            }
        }
        sign.base.z = (face > 0.0F ? face : static_cast<float>(params.lotDepth) * 0.5F) + (kShopSignDepth * 0.5F) + 0.01F;
        sign.onCanopy = sign.base.z > (static_cast<float>(params.lotDepth) * 0.5F) + 1.0F;
    }
    return signs;
}

}  // namespace mechapunk
