#pragma once

// A lab floor's tiles (LabInteriorWork.cpp, LabInteriorTower.cpp): which
// sides of a rectangle of tiles stand on an outside wall, and the rectangle
// inside those walls.

#include <cstdint>
#include <utility>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk::workgrid {

// Which sides of a rectangle of tiles face no tile where `keep` holds (most
// of the side): those stand on an outside wall (1 -x, 2 +x, 4 -z, 8 +z).
template <typename Keep>
[[nodiscard]] std::uint8_t FacadeOf(const kit::Rect& r, Keep keep) {
    const auto outside = [&](int count, auto tile) {
        int out = 0;
        for (int i = 0; i < count; ++i) {
            out += keep(tile(i).first, tile(i).second) ? 0 : 1;
        }
        return out * 2 > count;
    };
    std::uint8_t sides = 0;
    const int w = r.x1 - r.x0;
    const int d = r.z1 - r.z0;
    sides |= outside(d, [&](int i) { return std::pair{r.x0 - 1, r.z0 + i}; }) ? 1U : 0U;
    sides |= outside(d, [&](int i) { return std::pair{r.x1, r.z0 + i}; }) ? 2U : 0U;
    sides |= outside(w, [&](int i) { return std::pair{r.x0 + i, r.z0 - 1}; }) ? 4U : 0U;
    sides |= outside(w, [&](int i) { return std::pair{r.x0 + i, r.z1}; }) ? 8U : 0U;
    return sides;
}

// The rectangle inside the outside walls on `sides`.
[[nodiscard]] inline LabRect Inset(const kit::Rect& r, std::uint8_t sides, float wall) {
    return {static_cast<float>(r.x0) + ((sides & 1U) != 0 ? wall : 0.0F), static_cast<float>(r.x1) - ((sides & 2U) != 0 ? wall : 0.0F),
            static_cast<float>(r.z0) + ((sides & 4U) != 0 ? wall : 0.0F), static_cast<float>(r.z1) - ((sides & 8U) != 0 ? wall : 0.0F)};
}

// Inside the outside walls where it meets them.
template <typename Keep>
[[nodiscard]] LabRect Inside(const kit::Rect& r, Keep keep, float wall) {
    return Inset(r, FacadeOf(r, keep), wall);
}

}  // namespace mechapunk::workgrid
