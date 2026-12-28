// REQ-304
// City Hall's stonework, on the masses MassingOf puts down: pilasters on the
// block's front, cornices, and ribs up the windowless tower to the cap. All of it
// is `Parapet`: pale stone, which every level of detail draws.

#include <cstdint>
#include <initializer_list>

#include "BuildingKitInternal.hpp"

namespace mechapunk::kit {

void Builder::CivicMarks() {
    // Everything belongs to the floor it stands on, so an opened floor cuts it.
    const auto box = [this](std::uint32_t floor, vec3 low, vec3 high, PieceKind kind) {
        floor_ = floor;
        Add(low, high, kind);
    };
    const auto cornice = [&](const Mass& mass, float out) {
        const float y = Base(mass.endFloor);
        const float x0 = static_cast<float>(mass.x0) - out;
        const float x1 = static_cast<float>(mass.x1) + out;
        const float z0 = static_cast<float>(mass.z0) - out;
        const float z1 = static_cast<float>(mass.z1) + out;
        const std::uint32_t floor = mass.endFloor - 1;
        // Four beams round the roof's edge, a meter wide.
        box(floor, {x0, y - 0.7F, z1 - 1.0F}, {x1, y + 0.1F, z1}, PieceKind::Parapet);
        box(floor, {x0, y - 0.7F, z0}, {x1, y + 0.1F, z0 + 1.0F}, PieceKind::Parapet);
        box(floor, {x0, y - 0.7F, z0 + 1.0F}, {x0 + 1.0F, y + 0.1F, z1 - 1.0F}, PieceKind::Parapet);
        box(floor, {x1 - 1.0F, y - 0.7F, z0 + 1.0F}, {x1, y + 0.1F, z1 - 1.0F}, PieceKind::Parapet);
    };
    const Mass& base = masses_.at(0);
    const Mass& block = masses_.at(1);
    const Mass& shaft = masses_.at(2);
    const Mass& crown = masses_.at(3);
    // Pilasters on the street front, above the doors.
    constexpr int kPilasters = 12;
    const auto width = static_cast<float>(base.x1 - base.x0);
    for (int index = 0; index <= kPilasters; ++index) {
        const float x = 1.0F + ((width - 2.0F) * static_cast<float>(index) / static_cast<float>(kPilasters));
        for (std::uint32_t floor = 1; floor < base.endFloor; ++floor) {
            box(floor, {x - 0.6F, Base(floor), static_cast<float>(base.z1)},
                {x + 0.6F, Base(floor + 1), static_cast<float>(base.z1) + 0.8F}, PieceKind::Parapet);
        }
    }
    cornice(base, 0.9F);
    cornice(block, 0.9F);
    // Ribs on all four sides of the tower: broad ones at the corners, two
    // between them that leave the middle to the clock.
    for (const Mass* mass : {&shaft, &crown}) {
        const auto x0 = static_cast<float>(mass->x0);
        const auto x1 = static_cast<float>(mass->x1);
        const auto z0 = static_cast<float>(mass->z0);
        const auto z1 = static_cast<float>(mass->z1);
        const float side = x1 - x0;
        for (std::uint32_t floor = mass->firstFloor; floor < mass->endFloor; ++floor) {
            const float y0 = Base(floor);
            const float y1 = Base(floor + 1);
            for (const float x : {x0, x1}) {
                for (const float z : {z0, z1}) {
                    box(floor, {x - 0.9F, y0, z - 0.9F}, {x + 0.9F, y1, z + 0.9F}, PieceKind::Parapet);
                }
            }
            for (const float at : {0.15F * side, 0.85F * side}) {
                box(floor, {x0 + at - 0.5F, y0, z1}, {x0 + at + 0.5F, y1, z1 + 0.5F}, PieceKind::Parapet);
                box(floor, {x0 + at - 0.5F, y0, z0 - 0.5F}, {x0 + at + 0.5F, y1, z0}, PieceKind::Parapet);
                box(floor, {x1, y0, z0 + at - 0.5F}, {x1 + 0.5F, y1, z0 + at + 0.5F}, PieceKind::Parapet);
                box(floor, {x0 - 0.5F, y0, z0 + at - 0.5F}, {x0, y1, z0 + at + 0.5F}, PieceKind::Parapet);
            }
        }
        cornice(*mass, 1.4F);
    }
    // A stepped cap and a mast with a light.
    const float top = RoofOf(crown);
    const float cx = static_cast<float>(crown.x0 + crown.x1) * 0.5F;
    const float cz = static_cast<float>(crown.z0 + crown.z1) * 0.5F;
    const std::uint32_t last = crown.endFloor - 1;
    float y = top;
    for (const float half : {6.0F, 4.0F, 2.0F}) {
        box(last, {cx - half, y, cz - half}, {cx + half, y + 1.6F, cz + half}, PieceKind::Parapet);
        y += 1.6F;
    }
    box(last, {cx - 0.2F, y, cz - 0.2F}, {cx + 0.2F, y + 9.0F, cz + 0.2F}, PieceKind::Frame);
    box(last, {cx - 0.3F, y + 9.0F, cz - 0.3F}, {cx + 0.3F, y + 9.5F, cz + 0.3F}, PieceKind::Beacon);
}

}  // namespace mechapunk::kit
