// The outside of a building from its plates (task R, step R2): see
// Massing.hpp.

#include "Massing.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "Interior.hpp"
#include "Plates.hpp"
#include "mechapunk/sim/BuildingForm.hpp"

namespace mechapunk {
namespace {

constexpr float kHalfWidth = kFootprintWidthMeters * 0.5F;
constexpr float kHalfDepth = kFootprintDepthMeters * 0.5F;
constexpr float kSawtoothPitchDegrees = 20.0F;
constexpr int kSawteeth = 4;
// How far a pane stands out of its wall, and its thickness.
constexpr float kProud = 0.06F;

float Radians(float degrees) {
    return degrees * std::numbers::pi_v<float> / 180.0F;
}

std::uint32_t Hash(std::uint64_t id, std::uint32_t salt) {
    std::uint64_t hash = (id + 1) * 0x9E3779B97F4A7C15ULL + (salt * 0xC2B2AE3D27D4EB4FULL);
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

float Top(std::uint32_t floor) {
    return static_cast<float>(floor) * kFloorHeightMeters;
}

// A row of teeth along x over the whole footprint: each a tilted pane of
// glass rising toward +x and a steel wall closing its high side.
void SawtoothRoof(std::vector<RoofPiece>& pieces, float top) {
    const float tooth = kFootprintWidthMeters / static_cast<float>(kSawteeth);
    const float rise = tooth * std::tan(Radians(kSawtoothPitchDegrees));
    const float slope = tooth / std::cos(Radians(kSawtoothPitchDegrees));
    for (int index = 0; index < kSawteeth; ++index) {
        const float left = -kHalfWidth + (tooth * static_cast<float>(index));
        pieces.push_back({.x = left + (tooth * 0.5F), .y = top + (rise * 0.5F), .z = 0.0F,
                          .sizeX = slope, .sizeY = 0.25F, .sizeZ = kFootprintDepthMeters - 2.0F,
                          .rollZDegrees = kSawtoothPitchDegrees, .material = RoofMaterial::Glass});
        pieces.push_back({.x = left + tooth - 0.15F, .y = top, .z = 0.0F, .sizeX = 0.3F,
                          .sizeY = rise, .sizeZ = kFootprintDepthMeters - 2.0F,
                          .material = RoofMaterial::Steel});
    }
}

// Slabs along the stretches of a floor's outside walls that no floor above
// covers: the parapet round its roof, or a tower's crown. `inset` moves them
// in from the wall's face.
void Parapets(std::vector<RoofPiece>& pieces, const sim::Building& building, std::uint32_t floor,
              float height, float thick, RoofMaterial material) {
    const sim::CorePlace core = sim::CoreOf(building.style);
    const bool top = floor + 1 >= building.floors;
    const std::vector<PlateRect> above =
        top ? std::vector<PlateRect>{} : RectsOf(sim::PlateOf(building, floor + 1), core);
    const auto covered = [&](float x, float z) {
        return std::ranges::any_of(above, [&](const PlateRect& rect) {
            return x > rect.x0 && x < rect.x1 && z > rect.z0 && z < rect.z1;
        });
    };
    const float y = Top(floor + 1);
    constexpr float kStep = 0.25F;
    for (const OutsideWall& wall : OutlineOf(sim::PlateOf(building, floor), core)) {
        const bool alongX = wall.z0 == wall.z1;
        const float length = alongX ? wall.x1 - wall.x0 : wall.z1 - wall.z0;
        // The wall in runs that are open to the sky.
        float runStart = -1.0F;
        const auto close = [&](float end) {
            if (runStart < 0.0F || end - runStart < 0.2F) {
                runStart = -1.0F;
                return;
            }
            const float middle = (runStart + end) * 0.5F;
            const float span = end - runStart;
            RoofPiece piece{.y = y, .sizeY = height, .material = material};
            if (alongX) {
                piece.x = wall.x0 + middle;
                piece.z = wall.z0 - (wall.outZ * thick * 0.5F);
                piece.sizeX = span;
                piece.sizeZ = thick;
            } else {
                piece.x = wall.x0 - (wall.outX * thick * 0.5F);
                piece.z = wall.z0 + middle;
                piece.sizeX = thick;
                piece.sizeZ = span;
            }
            pieces.push_back(piece);
            runStart = -1.0F;
        };
        for (float at = 0.0F; at < length; at += kStep) {
            const float sample = std::min(at + (kStep * 0.5F), length);
            const float x = alongX ? wall.x0 + sample : wall.x0 - (wall.outX * 0.5F);
            const float z = alongX ? wall.z0 - (wall.outZ * 0.5F) : wall.z0 + sample;
            if (covered(x, z)) {
                close(at);
            } else if (runStart < 0.0F) {
                runStart = at;
            }
        }
        close(length);
    }
}

enum class Kit : std::uint8_t { Punched, Ribbon, Curtain };

Kit KitOf(sim::BuildingStyle style) {
    switch (style) {
        case sim::BuildingStyle::PointTower:
        case sim::BuildingStyle::Skyscraper:
        case sim::BuildingStyle::TwinTowers:
            return Kit::Curtain;
        case sim::BuildingStyle::Terraced:
        case sim::BuildingStyle::Stacked:
        case sim::BuildingStyle::Shed:
            return Kit::Ribbon;
        default:
            return Kit::Punched;
    }
}

}  // namespace

std::vector<MassBox> MassingOf(const sim::Building& building) {
    const sim::CorePlace core = sim::CoreOf(building.style);
    std::vector<MassBox> boxes;
    // Runs still open: a rectangle and the box it grows.
    std::vector<std::pair<PlateRect, std::size_t>> open;
    for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
        const std::vector<PlateRect> rects = RectsOf(sim::PlateOf(building, floor), core);
        std::vector<std::pair<PlateRect, std::size_t>> still;
        for (const PlateRect& rect : rects) {
            const auto found = std::ranges::find_if(open, [&](const auto& run) {
                return run.first == rect;
            });
            if (found != open.end()) {
                boxes[found->second].endFloor = floor + 1;
                still.push_back(*found);
            } else {
                boxes.push_back({.x0 = rect.x0, .x1 = rect.x1, .z0 = rect.z0, .z1 = rect.z1,
                                 .firstFloor = floor, .endFloor = floor + 1});
                still.emplace_back(rect, boxes.size() - 1);
            }
        }
        open = std::move(still);
    }
    return boxes;
}

std::vector<FacadePane> FacadeOf(const sim::Building& building) {
    const sim::CorePlace core = sim::CoreOf(building.style);
    const Kit kit = KitOf(building.style);
    const bool habitat = building.kind == sim::BuildingKind::Habitat;
    std::vector<FacadePane> panes;
    for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
        const sim::FloorPlate plate = sim::PlateOf(building, floor);
        const float base = Top(floor);
        std::uint32_t index = 0;
        for (const OutsideWall& wall : OutlineOf(plate, core)) {
            const bool alongX = wall.z0 == wall.z1;
            const float length = alongX ? wall.x1 - wall.x0 : wall.z1 - wall.z0;
            // A pane of `width` along the wall at `along` from its start,
            // `bottom` to `top` above the floor.
            const auto pane = [&](float along, float width, float bottom, float top,
                                  PaneKind kind, float proud) {
                FacadePane out{.y = base + ((bottom + top) * 0.5F), .sizeY = top - bottom,
                               .kind = kind, .floor = floor, .index = index++};
                if (alongX) {
                    out.x = wall.x0 + along;
                    out.z = wall.z0 + (wall.outZ * proud * 0.5F);
                    out.sizeX = width;
                    out.sizeZ = proud * 2.0F;
                } else {
                    out.x = wall.x0 + (wall.outX * proud * 0.5F);
                    out.z = wall.z0 + along;
                    out.sizeX = proud * 2.0F;
                    out.sizeZ = width;
                }
                panes.push_back(out);
            };
            if (plate.plant) {
                pane(length * 0.5F, length, 0.3F, 2.9F, PaneKind::Louvre, 0.1F);
                continue;
            }
            if (wall.gallery) {
                // An open deck: its parapet, and the corridor's glass behind.
                pane(length * 0.5F, length, 0.0F, 1.1F, PaneKind::Rail, 0.15F);
                for (const float middle : WindowsAlong(wall, core)) {
                    pane(middle, 1.6F, 1.2F, 2.4F, PaneKind::Window, kProud);
                }
                continue;
            }
            for (const float middle : WindowsAlong(wall, core)) {
                if (wall.core) {
                    // Slits lighting the stairs.
                    pane(middle, 0.5F, 0.5F, 2.9F, PaneKind::Window, kProud);
                } else if (floor == 0 && wall.outZ != 0.0F && (habitat || kit == Kit::Curtain)) {
                    // Shop or lobby glass at street level.
                    pane(middle, 3.0F, 0.1F, 2.8F, PaneKind::Window, kProud);
                } else if (kit == Kit::Curtain) {
                    pane(middle, 3.4F, 0.15F, 3.05F, PaneKind::Window, kProud);
                } else if (kit == Kit::Ribbon && alongX) {
                    pane(middle, 3.3F, 1.0F, 2.2F, PaneKind::Window, kProud);
                } else {
                    pane(middle, 1.6F, 0.9F, 2.3F, PaneKind::Window, kProud);
                }
            }
        }
    }
    return panes;
}

std::vector<RoofPiece> RoofOf(const sim::Building& building) {
    std::vector<RoofPiece> pieces;
    const sim::CorePlace core = sim::CoreOf(building.style);
    const std::vector<MassBox> boxes = MassingOf(building);
    const std::uint64_t id = building.id.value;
    if (building.style == sim::BuildingStyle::Shed) {
        SawtoothRoof(pieces, Top(building.floors));
        return pieces;
    }
    // A parapet round every roof, at the top and on every setback.
    for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
        const bool last = floor + 1 == building.floors;
        if (last || sim::PlateOf(building, floor + 1) != sim::PlateOf(building, floor)) {
            Parapets(pieces, building, floor, 0.9F, 0.25F, RoofMaterial::Concrete);
        }
    }
    // Planters on the terraces a setback leaves on a habitat, one a bay.
    for (const MassBox& box : boxes) {
        if (building.kind != sim::BuildingKind::Habitat || box.endFloor >= building.floors ||
            (box.z1 - box.z0) < 4.0F) {
            continue;
        }
        const std::vector<PlateRect> above =
            RectsOf(sim::PlateOf(building, box.endFloor), core);
        const float z = (box.z0 + box.z1) * 0.5F;
        for (float x = box.x0 + (kBayMeters * 0.5F); x < box.x1; x += kBayMeters) {
            const bool open = std::ranges::none_of(above, [&](const PlateRect& rect) {
                return x > rect.x0 && x < rect.x1 && z > rect.z0 && z < rect.z1;
            });
            if (open) {
                pieces.push_back({.x = x, .y = Top(box.endFloor), .z = z, .sizeX = 1.2F,
                                  .sizeY = 0.6F, .sizeZ = 0.9F,
                                  .material = RoofMaterial::Planter});
            }
        }
    }
    // The highest roof: the core's, which every style carries to the top.
    const MassBox& crownBox = boxes.front();
    const float top = Top(building.floors);
    const auto spot = [&](std::uint32_t salt) {
        // A point on the top floor's rectangles, by the hash.
        std::vector<const MassBox*> tops;
        for (const MassBox& box : boxes) {
            if (box.endFloor == building.floors && (box.x1 - box.x0) > 3.0F) {
                tops.push_back(&box);
            }
        }
        const MassBox& box = *tops.at(Hash(id, salt) % tops.size());
        const float across = static_cast<float>(Hash(id, salt + 50) % 100) / 100.0F;
        const float deep = static_cast<float>(Hash(id, salt + 99) % 100) / 100.0F;
        return std::pair{box.x0 + 1.2F + (across * ((box.x1 - box.x0) - 2.4F)),
                         box.z0 + 1.2F + (deep * ((box.z1 - box.z0) - 2.4F))};
    };
    const auto tank = spot(1);
    pieces.push_back({.x = tank.first, .y = top, .z = tank.second, .sizeX = 0.4F,
                      .sizeY = 1.0F, .sizeZ = 0.4F, .material = RoofMaterial::Steel});
    pieces.push_back({.x = tank.first, .y = top + 1.0F, .z = tank.second, .sizeX = 2.2F,
                      .sizeY = 2.2F, .sizeZ = 2.2F, .material = RoofMaterial::Steel});
    const std::uint32_t vents = 1 + (Hash(id, 2) % 3);
    for (std::uint32_t vent = 0; vent < vents; ++vent) {
        const auto at = spot(10 + vent);
        pieces.push_back({.x = at.first, .y = top, .z = at.second, .sizeX = 0.6F,
                          .sizeY = 1.2F + (static_cast<float>(Hash(id, 20 + vent) % 3) * 0.4F),
                          .sizeZ = 0.6F, .material = RoofMaterial::Steel});
    }
    // The core rises a floor above the roof as its machine room.
    pieces.push_back({.x = (crownBox.x0 + crownBox.x1) * 0.5F, .y = top,
                      .z = (crownBox.z0 + crownBox.z1) * 0.5F - 2.0F,
                      .sizeX = crownBox.x1 - crownBox.x0, .sizeY = 2.6F, .sizeZ = 6.0F,
                      .material = RoofMaterial::Concrete});
    const float coreX = CoreMiddle(core);
    const bool tower = building.style == sim::BuildingStyle::Skyscraper ||
                       building.style == sim::BuildingStyle::PointTower ||
                       building.style == sim::BuildingStyle::TwinTowers;
    if (tower) {
        // A steel crown round the top floor, and on a skyscraper a spire.
        Parapets(pieces, building, building.floors - 1, 3.5F, 0.2F, RoofMaterial::Steel);
        if (building.style == sim::BuildingStyle::Skyscraper) {
            const float spire = std::min(30.0F, top * 0.2F);
            pieces.push_back({.x = coreX, .y = top + 2.6F, .z = -1.0F, .sizeX = 0.5F,
                              .sizeY = spire, .sizeZ = 0.5F, .material = RoofMaterial::Steel});
            pieces.push_back({.x = coreX, .y = top + 2.6F + spire, .z = -1.0F, .sizeX = 0.5F,
                              .sizeY = 0.5F, .sizeZ = 0.5F, .material = RoofMaterial::Beacon});
        }
    }
    // An aerial with a beacon, and sometimes a dish.
    const auto aerial = spot(30);
    pieces.push_back({.x = aerial.first, .y = top, .z = aerial.second, .sizeX = 0.12F,
                      .sizeY = 5.0F, .sizeZ = 0.12F, .material = RoofMaterial::Steel});
    pieces.push_back({.x = aerial.first, .y = top + 5.0F, .z = aerial.second, .sizeX = 0.3F,
                      .sizeY = 0.3F, .sizeZ = 0.3F, .material = RoofMaterial::Beacon});
    if (Hash(id, 3) % 2 == 0) {
        const auto dish = spot(40);
        pieces.push_back({.x = dish.first, .y = top, .z = dish.second, .sizeX = 0.2F,
                          .sizeY = 1.2F, .sizeZ = 0.2F, .material = RoofMaterial::Steel});
        pieces.push_back({.x = dish.first, .y = top + 1.2F, .z = dish.second, .sizeX = 1.6F,
                          .sizeY = 0.15F, .sizeZ = 1.6F, .rollXDegrees = 40.0F,
                          .material = RoofMaterial::Concrete});
    }
    return pieces;
}

float SignHeightMeters(const sim::Building& building) {
    const sim::CorePlace core = sim::CoreOf(building.style);
    // Floors from the ground whose street face is whole across the middle
    // third of the footprint.
    std::uint32_t whole = 0;
    for (; whole < building.floors; ++whole) {
        const auto walls = OutlineOf(sim::PlateOf(building, whole), core);
        const bool front = std::ranges::any_of(walls, [](const OutsideWall& wall) {
            return wall.outZ > 0.0F && wall.z0 >= kHalfDepth - 0.01F && wall.x0 <= -4.0F &&
                   wall.x1 >= 4.0F;
        });
        if (!front) {
            break;
        }
    }
    const float height = Top(building.floors);
    return std::max(2.0F, std::min(height * 0.6F, Top(std::max(whole, 1U)) - 1.0F));
}

}  // namespace mechapunk
