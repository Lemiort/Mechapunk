// REQ-113
// The doors of the ground floor on the street: a frame through the wall and a
// leaf on each face of it, so a door is seen from the street and from inside,
// where the cutaway keeps the leaves (they are fittings) and cuts the wall.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "BuildingKitInternal.hpp"

namespace mechapunk::kit {

namespace {
constexpr float kLeaf = 0.9F;
constexpr float kHead = 2.2F;
constexpr float kLeafThick = 0.08F;
constexpr float kProud = 0.03F;  // How far a leaf stands out of its face.
}  // namespace

void Builder::StreetDoors() {
    if (!p_.ornaments) {
        return;
    }
    const std::uint32_t before = floor_;
    floor_ = 0;
    const Floorplate plate = PlateAt(0);
    for (const float x : p_.streetDoors) {
        // The wall nearest the street there.
        const int column = std::clamp(static_cast<int>(std::floor(x)), 0, p_.lotWidth - 1);
        int line = p_.lotDepth;
        while (line > 0 && plate.At(column, line - 1) < 0) {
            --line;
        }
        if (line == 0) {
            continue;
        }
        const Edge edge{.alongX = true, .line = line, .a0 = 0, .a1 = p_.lotWidth, .out = 1.0F,
                        .mass = plate.At(column, line - 1)};
        // The front door has two leaves.
        const int leaves = p_.doorX && std::abs(*p_.doorX - x) < 0.5F ? 2 : 1;
        const float s0 = x - (kLeaf * 0.5F * static_cast<float>(leaves));
        const float s1 = x + (kLeaf * 0.5F * static_cast<float>(leaves));
        const float y0 = p_.slabThickness;
        const float wall = p_.wallThickness;
        OrnamentAlong(edge, s0 - 0.08F, s1 + 0.08F, y0, y0 + kHead + 0.08F, -wall - 0.02F, 0.02F, Ornament::DoorFrame,
                      PieceKind::Frame);
        for (int leaf = 0; leaf < leaves; ++leaf) {
            const float a = s0 + (kLeaf * static_cast<float>(leaf));
            for (const float d : {kProud - kLeafThick, -wall - kProud}) {
                OrnamentAlong(edge, a, a + kLeaf, y0, y0 + kHead, d, d + kLeafThick, Ornament::Door,
                              PieceKind::Furniture);
            }
        }
    }
    floor_ = before;
}

}  // namespace mechapunk::kit
