// Floor plates as rectangles and outlines (task R, step R2): see Plates.hpp.

#include "Plates.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

namespace mechapunk {

namespace {

constexpr float kHalfWidth = 13.0F;

}  // namespace

float CoreWest(CorePlace core) {
    return core == CorePlace::West ? -kHalfWidth : -kCoreWidthMeters * 0.5F;
}

float CoreEast(CorePlace core) {
    return CoreWest(core) + kCoreWidthMeters;
}

float CoreMiddle(CorePlace core) {
    return CoreWest(core) + (kCoreWidthMeters * 0.5F);
}

float ArmStart(CorePlace core, std::uint32_t arm) {
    return arm == 0 ? CoreEast(core) : CoreWest(core);
}

float ArmDirection(std::uint32_t arm) {
    return arm == 0 ? 1.0F : -1.0F;
}

std::vector<PlateRect> RectsOf(const FloorPlate& plate, CorePlace core) {
    std::vector<PlateRect> rects;
    const bool slim = plate.slimCore;
    rects.push_back({.x0 = CoreWest(core),
                     .x1 = CoreEast(core),
                     .z0 = slim ? kSlimCoreBack : -kPlateHalfDepth,
                     .z1 = slim ? kSlimCoreFront : kPlateHalfDepth,
                     .kind = RectKind::Core});
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        const auto front = static_cast<float>(plate.bays.at(arm * 2));
        const auto back = static_cast<float>(plate.bays.at((arm * 2) + 1));
        const float longest = std::max(front, back);
        if (longest == 0.0F) {
            continue;
        }
        const float start = ArmStart(core, arm);
        const float direction = ArmDirection(arm);
        const auto span = [&](float bays) {
            const float end = start + (direction * bays * kBayMeters);
            return std::pair{std::min(start, end), std::max(start, end)};
        };
        if (front > 0.0F) {
            const auto [x0, x1] = span(front);
            rects.push_back({.x0 = x0, .x1 = x1, .z0 = 0.0F, .z1 = kPlateHalfDepth,
                             .kind = RectKind::Front, .arm = arm});
        }
        if (back > 0.0F) {
            const auto [x0, x1] = span(back);
            rects.push_back({.x0 = x0, .x1 = x1, .z0 = -kPlateHalfDepth, .z1 = 0.0F,
                             .kind = RectKind::Back, .arm = arm});
        }
        const auto [x0, x1] = span(longest);
        rects.push_back({.x0 = x0, .x1 = x1, .z0 = -kGalleryFace, .z1 = kGalleryFace,
                         .kind = RectKind::Corridor, .arm = arm});
    }
    return rects;
}

std::vector<OutsideWall> OutlineOf(const FloorPlate& plate, CorePlace core) {
    const std::vector<PlateRect> rects = RectsOf(plate, core);
    // Every rectangle edge cut at every other edge's ends, then the pieces
    // with the inside on one side only are outside walls.
    std::set<float> xs;
    std::set<float> zs;
    for (const PlateRect& rect : rects) {
        xs.insert({rect.x0, rect.x1});
        zs.insert({rect.z0, rect.z1});
    }
    const std::vector<float> xv(xs.begin(), xs.end());
    const std::vector<float> zv(zs.begin(), zs.end());
    const auto inside = [&](float x, float z) {
        return std::ranges::any_of(rects, [&](const PlateRect& rect) {
            return x > rect.x0 && x < rect.x1 && z > rect.z0 && z < rect.z1;
        });
    };
    const auto coreAt = [&](float x, float z) {
        const PlateRect& c = rects.front();
        return x > c.x0 && x < c.x1 && z > c.z0 && z < c.z1;
    };
    constexpr float kNudge = 0.01F;
    std::vector<OutsideWall> pieces;
    // Walls along x, at each z line, cell by cell.
    for (const float z : zv) {
        for (std::size_t i = 0; i + 1 < xv.size(); ++i) {
            const float mid = (xv[i] + xv[i + 1]) * 0.5F;
            const bool below = inside(mid, z - kNudge);
            const bool above = inside(mid, z + kNudge);
            if (below != above) {
                const float out = above ? -1.0F : 1.0F;
                const float inZ = z - (out * kNudge);
                pieces.push_back({.x0 = xv[i], .z0 = z, .x1 = xv[i + 1], .z1 = z,
                                  .outX = 0.0F, .outZ = out,
                                  .core = coreAt(mid, inZ),
                                  .gallery = std::abs(z) < kGalleryFace + 0.01F});
            }
        }
    }
    // Walls along z, at each x line.
    for (const float x : xv) {
        for (std::size_t i = 0; i + 1 < zv.size(); ++i) {
            const float mid = (zv[i] + zv[i + 1]) * 0.5F;
            const bool west = inside(x - kNudge, mid);
            const bool east = inside(x + kNudge, mid);
            if (west != east) {
                const float out = east ? -1.0F : 1.0F;
                pieces.push_back({.x0 = x, .z0 = zv[i], .x1 = x, .z1 = zv[i + 1],
                                  .outX = out, .outZ = 0.0F,
                                  .core = coreAt(x - (out * kNudge), mid),
                                  .gallery = false});
            }
        }
    }
    // Join pieces that continue one another with the same facing and kind.
    std::vector<OutsideWall> walls;
    for (const OutsideWall& piece : pieces) {
        if (!walls.empty()) {
            OutsideWall& last = walls.back();
            const bool continues = last.outX == piece.outX && last.outZ == piece.outZ &&
                                   last.core == piece.core && last.gallery == piece.gallery &&
                                   last.x1 == piece.x0 && last.z1 == piece.z0;
            if (continues) {
                last.x1 = piece.x1;
                last.z1 = piece.z1;
                continue;
            }
        }
        walls.push_back(piece);
    }
    return walls;
}

std::vector<float> WindowsAlong(const OutsideWall& wall, CorePlace core) {
    std::vector<float> middles;
    const bool alongX = wall.z0 == wall.z1;
    const float start = alongX ? wall.x0 : wall.z0;
    const float end = alongX ? wall.x1 : wall.z1;
    const float length = end - start;
    if (length < 1.0F) {
        return middles;
    }
    if (alongX && !wall.core) {
        // The middle of each bay, counting bays out from the core.
        const float origin = wall.x0 >= CoreEast(core) ? CoreEast(core) : CoreWest(core);
        const float first = std::ceil(((start - origin) / kBayMeters) - 0.5F);
        for (float bay = first;; bay += 1.0F) {
            const float middle = origin + ((bay + 0.5F) * kBayMeters);
            if (middle > end - 0.8F) {
                break;
            }
            if (middle > start + 0.8F) {
                middles.push_back(middle - start);
            }
        }
        return middles;
    }
    // Evenly between the places where corridor walls meet a wall along z,
    // so no window falls on one.
    std::vector<float> cuts{start, end};
    if (!alongX) {
        for (const float z : {-kGalleryFace, kGalleryFace}) {
            if (z > start + 0.5F && z < end - 0.5F) {
                cuts.push_back(z);
            }
        }
        std::ranges::sort(cuts);
    }
    for (std::size_t piece = 1; piece < cuts.size(); ++piece) {
        const float from = cuts[piece - 1];
        const float span = cuts[piece] - from;
        if (span < 1.8F) {
            continue;
        }
        const int count = std::max(1, static_cast<int>(std::lround(span / kBayMeters)));
        for (int index = 0; index < count; ++index) {
            middles.push_back((from - start) + (span * (static_cast<float>(index) + 0.5F) /
                                                static_cast<float>(count)));
        }
    }
    return middles;
}

// The shape of every floor, verbatim from the simulation's BuildingForm.cpp
// (task S5c moved it here: the sim's rooms now come off the architect's
// plan, and the view keeps its own copy of the plates). Which bays each
// floor has, so the view reads one shape.

namespace {

using Bays = std::array<std::uint8_t, kPlateSides>;

// A number from the id and a salt, the same on every machine, for the choices
// a style leaves open (how many floors a band has, which way a setback goes).
std::uint32_t Mix(sim::EntityId id, std::uint32_t salt) noexcept {
    std::uint64_t hash = (id.value + 1) * 0x9E3779B97F4A7C15ULL;
    hash ^= static_cast<std::uint64_t>(salt) * 0xC2B2AE3D27D4EB4FULL;
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

FloorPlate Shape(sim::BuildingKind kind, sim::BuildingStyle style, sim::EntityId id,
                 std::uint32_t floors, std::uint32_t floor) noexcept {
    const bool middle = CoreOf(style) == CorePlace::Middle;
    const FloorPlate whole{.bays = middle ? Bays{3, 3, 3, 3} : Bays{6, 6, 0, 0}};
    if (floor == 0 || floor >= floors) {
        return whole;
    }
    const bool habitat = kind == sim::BuildingKind::Habitat;
    // Floors above the ground floor, and this one's place among them.
    const std::uint32_t upper = floors - 1;
    const std::uint32_t level = floor - 1;
    switch (style) {
        case sim::BuildingStyle::Slab:
        case sim::BuildingStyle::Shed:
        case sim::BuildingStyle::Dorm:
            return whole;
        case sim::BuildingStyle::Setback: {
            const std::uint32_t top = std::max(1U, floors / 3);
            if (floor + top < floors) {
                return whole;
            }
            // Homes may keep their back wing whole and step only the street
            // face back; offices pull the east end in.
            return {.bays = habitat && Mix(id, 1) % 2 == 0 ? Bays{3, 6, 0, 0}
                                                           : Bays{4, 4, 0, 0}};
        }
        case sim::BuildingStyle::Terraced: {
            // Four bands, each a bay shorter on the street side.
            const auto band = static_cast<std::uint8_t>((level * 4) / upper);
            const auto front = static_cast<std::uint8_t>(6 - band);
            return {.bays = Bays{front, habitat ? std::uint8_t{6} : front, 0, 0}};
        }
        case sim::BuildingStyle::Gallery:
            return {.bays = Bays{0, 6, 0, 0}};
        case sim::BuildingStyle::PointTower: {
            const std::uint32_t crown = floors >= 10 ? 2 : 1;
            return floor + crown >= floors ? FloorPlate{.bays = Bays{2, 2, 2, 2}} : whole;
        }
        case sim::BuildingStyle::Skyscraper: {
            if (floor <= 2) {
                return whole;
            }
            // Whole to three fifths of the height, then a bay shorter each way
            // to seventeen twentieths, then a crown of one bay a side.
            FloorPlate plate{.bays = floor * 20 < floors * 12   ? Bays{3, 3, 3, 3}
                                     : floor * 20 < floors * 17 ? Bays{2, 2, 2, 2}
                                                                : Bays{1, 1, 1, 1}};
            // A floor of machines every twelfth, never among the top three.
            plate.plant = floor % 12 == 11 && floor + 3 < floors;
            return plate;
        }
        case sim::BuildingStyle::TwinTowers: {
            if (floor <= 1) {
                return whole;
            }
            FloorPlate plate = whole;
            // A sky bridge every eighth floor: the core runs out to both faces.
            plate.slimCore = floor % 8 != 7;
            return plate;
        }
    }
    return whole;
}

}  // namespace

CorePlace CoreOf(sim::BuildingStyle style) noexcept {
    switch (style) {
        case sim::BuildingStyle::PointTower:
        case sim::BuildingStyle::Skyscraper:
        case sim::BuildingStyle::TwinTowers:
            return CorePlace::Middle;
        default:
            return CorePlace::West;
    }
}

std::uint32_t MaxArmBays(CorePlace core) noexcept {
    return core == CorePlace::West ? 6 : 3;
}

FloorPlate PlateOf(sim::BuildingKind kind, sim::BuildingStyle style, sim::EntityId id,
                   std::uint32_t floors, std::uint32_t floor) noexcept {
    FloorPlate plate = Shape(kind, style, id, floors, floor);
    if (kind == sim::BuildingKind::Workplace) {
        // An arm of two sides of different lengths becomes the shorter.
        for (std::size_t side = 0; side < kPlateSides; side += 2) {
            std::uint8_t& front = plate.bays.at(side);
            std::uint8_t& back = plate.bays.at(side + 1);
            if (front != 0 && back != 0) {
                front = back = std::min(front, back);
            }
        }
    }
    return plate;
}

FloorPlate PlateOf(const sim::Building& building, std::uint32_t floor) noexcept {
    return PlateOf(building.kind, building.style, building.id, building.floors, floor);
}

std::uint32_t ArmBays(const FloorPlate& plate, std::uint32_t arm) noexcept {
    const std::size_t side = arm == 0 ? kEastFront : kWestFront;
    return std::max(plate.bays.at(side), plate.bays.at(side + 1));
}

std::uint32_t BaysOf(sim::ApartmentClass kind) noexcept {
    switch (kind) {
        case sim::ApartmentClass::Dorm: return 1;
        case sim::ApartmentClass::Studio: return 2;
        case sim::ApartmentClass::OneBedroom: return 3;
        case sim::ApartmentClass::TwoBedroom: return 6;
        default: return 0;
    }
}

std::uint32_t HomesOn(const FloorPlate& plate, sim::ApartmentClass kind) noexcept {
    if (plate.plant || kind == sim::ApartmentClass::None) {
        return 0;
    }
    std::uint32_t total = 0;
    for (const std::uint8_t bays : plate.bays) {
        total += bays;
    }
    if (kind == sim::ApartmentClass::Penthouse) {
        return total >= 4 ? 1 : 0;
    }
    std::uint32_t homes = 0;
    for (const std::uint8_t bays : plate.bays) {
        homes += bays / BaysOf(kind);
    }
    return homes;
}

sim::ApartmentClass FitClass(const FloorPlate& plate, sim::ApartmentClass wanted) noexcept {
    sim::ApartmentClass kind = wanted;
    while (kind > sim::ApartmentClass::Dorm && HomesOn(plate, kind) == 0) {
        kind = static_cast<sim::ApartmentClass>(static_cast<std::uint8_t>(kind) - 1);
    }
    return kind == sim::ApartmentClass::None ? sim::ApartmentClass::Dorm : kind;
}

std::uint32_t WorkspacesOn(const FloorPlate& plate) noexcept {
    if (plate.plant) {
        return 0;
    }
    std::uint32_t count = 0;
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        const std::uint32_t bays = ArmBays(plate, arm);
        count += bays >= 5 ? 2 : (bays >= 1 ? 1 : 0);
    }
    return count;
}

std::uint32_t WingsOn(const FloorPlate& plate) noexcept {
    if (plate.plant) {
        return 0;
    }
    return (ArmBays(plate, 0) > 0 ? 1U : 0U) + (ArmBays(plate, 1) > 0 ? 1U : 0U);
}

std::uint32_t StoresOn(const FloorPlate& plate) noexcept {
    return ((ArmBays(plate, 0) * 2) / 3) + ((ArmBays(plate, 1) * 2) / 3);
}

}  // namespace mechapunk
