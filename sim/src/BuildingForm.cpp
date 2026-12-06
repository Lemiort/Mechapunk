// The plates of every style (task R, step R1): which bays each floor has, so
// the generator, the sites and the view read one shape.

#include "mechapunk/sim/BuildingForm.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace mechapunk::sim {

namespace {

using Bays = std::array<std::uint8_t, kPlateSides>;

// A number from the id and a salt, the same on every machine, for the choices
// a style leaves open (how many floors a band has, which way a setback goes).
std::uint32_t Mix(EntityId id, std::uint32_t salt) noexcept {
    std::uint64_t hash = (id.value + 1) * 0x9E3779B97F4A7C15ULL;
    hash ^= static_cast<std::uint64_t>(salt) * 0xC2B2AE3D27D4EB4FULL;
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

FloorPlate Shape(BuildingKind kind, BuildingStyle style, EntityId id,
                 std::uint32_t floors, std::uint32_t floor) noexcept {
    const bool middle = CoreOf(style) == CorePlace::Middle;
    const FloorPlate whole{.bays = middle ? Bays{3, 3, 3, 3} : Bays{6, 6, 0, 0}};
    if (floor == 0 || floor >= floors) {
        return whole;
    }
    const bool habitat = kind == BuildingKind::Habitat;
    // Floors above the ground floor, and this one's place among them.
    const std::uint32_t upper = floors - 1;
    const std::uint32_t level = floor - 1;
    switch (style) {
        case BuildingStyle::Slab:
        case BuildingStyle::Shed:
            return whole;
        case BuildingStyle::Setback: {
            const std::uint32_t top = std::max(1U, floors / 3);
            if (floor + top < floors) {
                return whole;
            }
            // Homes may keep their back wing whole and step only the street
            // face back; offices pull the east end in.
            return {.bays = habitat && Mix(id, 1) % 2 == 0 ? Bays{3, 6, 0, 0}
                                                           : Bays{4, 4, 0, 0}};
        }
        case BuildingStyle::Terraced: {
            // Four bands, each a bay shorter on the street side.
            const auto band = static_cast<std::uint8_t>((level * 4) / upper);
            const auto front = static_cast<std::uint8_t>(6 - band);
            return {.bays = Bays{front, habitat ? std::uint8_t{6} : front, 0, 0}};
        }
        case BuildingStyle::Gallery:
            return {.bays = Bays{0, 6, 0, 0}};
        case BuildingStyle::Stacked: {
            const std::uint32_t size = 3 + (Mix(id, 2) % 2);
            const bool odd = (level / size) % 2 == 1;
            if (habitat) {
                return {.bays = odd ? Bays{3, 6, 0, 0} : Bays{6, 3, 0, 0}};
            }
            return {.bays = odd ? Bays{0, 6, 0, 0} : Bays{6, 0, 0, 0}};
        }
        case BuildingStyle::Staggered: {
            const std::uint32_t size = 3 + (Mix(id, 3) % 3);
            const bool odd = (level / size) % 2 == 1;
            return {.bays = odd ? Bays{0, 3, 3, 0} : Bays{3, 0, 0, 3}};
        }
        case BuildingStyle::PointTower: {
            const std::uint32_t crown = floors >= 10 ? 2 : 1;
            return floor + crown >= floors ? FloorPlate{.bays = Bays{2, 2, 2, 2}} : whole;
        }
        case BuildingStyle::Skyscraper: {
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
        case BuildingStyle::TwinTowers: {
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

CorePlace CoreOf(BuildingStyle style) noexcept {
    switch (style) {
        case BuildingStyle::Staggered:
        case BuildingStyle::PointTower:
        case BuildingStyle::Skyscraper:
        case BuildingStyle::TwinTowers:
            return CorePlace::Middle;
        default:
            return CorePlace::West;
    }
}

std::uint32_t MaxArmBays(CorePlace core) noexcept {
    return core == CorePlace::West ? 6 : 3;
}

FloorPlate PlateOf(BuildingKind kind, BuildingStyle style, EntityId id,
                   std::uint32_t floors, std::uint32_t floor) noexcept {
    FloorPlate plate = Shape(kind, style, id, floors, floor);
    if (kind == BuildingKind::Workplace) {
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

FloorPlate PlateOf(const Building& building, std::uint32_t floor) noexcept {
    return PlateOf(building.kind, building.style, building.id, building.floors, floor);
}

std::uint32_t ArmBays(const FloorPlate& plate, std::uint32_t arm) noexcept {
    const std::size_t side = arm == 0 ? kEastFront : kWestFront;
    return std::max(plate.bays.at(side), plate.bays.at(side + 1));
}

std::uint32_t BaysOf(ApartmentClass kind) noexcept {
    switch (kind) {
        case ApartmentClass::Dorm: return 1;
        case ApartmentClass::Studio: return 2;
        case ApartmentClass::OneBedroom: return 3;
        case ApartmentClass::TwoBedroom: return 6;
        default: return 0;
    }
}

std::uint32_t HomesOn(const FloorPlate& plate, ApartmentClass kind) noexcept {
    if (plate.plant || kind == ApartmentClass::None) {
        return 0;
    }
    std::uint32_t total = 0;
    for (const std::uint8_t bays : plate.bays) {
        total += bays;
    }
    if (kind == ApartmentClass::Penthouse) {
        return total >= 4 ? 1 : 0;
    }
    std::uint32_t homes = 0;
    for (const std::uint8_t bays : plate.bays) {
        homes += bays / BaysOf(kind);
    }
    return homes;
}

ApartmentClass FitClass(const FloorPlate& plate, ApartmentClass wanted) noexcept {
    ApartmentClass kind = wanted;
    while (kind > ApartmentClass::Dorm && HomesOn(plate, kind) == 0) {
        kind = static_cast<ApartmentClass>(static_cast<std::uint8_t>(kind) - 1);
    }
    return kind == ApartmentClass::None ? ApartmentClass::Dorm : kind;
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

}  // namespace mechapunk::sim
