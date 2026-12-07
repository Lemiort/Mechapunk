#pragma once

// Interiors of the building lab's homes (dorm, apartment slab, setback
// block, terraced, deck access). A core of stairs and lifts stands in the
// part of the footprint every floor shares, so it runs straight up the
// building; a corridor runs along the floor through the core (deck access
// has none: its homes open onto the walkways); the strips on either side
// are cut into homes along the facade's bays, so every party wall meets the
// outside wall between two windows. A dorm has a room a bay; other blocks
// have a big flat on each corner and studios or flats between, two or three
// bays by the seed. The ground floor of a block with a shopfront has shops
// on the street and a lobby from the front door to the core.
//
// Lot meters, as in BuildingKit.hpp (x along the street, z from the back of
// the lot to the street, y up), not centred.

#include <cstdint>
#include <vector>

#include "BuildingKit.hpp"

namespace mechapunk {

enum class LabSpace : std::uint8_t { Lobby, Shop, DormRoom, Studio, Flat };
inline constexpr int kLabSpaces = 5;
[[nodiscard]] const char* LabSpaceName(LabSpace space);

struct LabRect {
    float x0{};
    float x1{};
    float z0{};
    float z1{};
    [[nodiscard]] float Width() const { return x1 - x0; }
    [[nodiscard]] float Depth() const { return z1 - z0; }
};

struct LabUnit {
    LabSpace kind{LabSpace::Studio};
    LabRect rect;  // Between the lines of its walls.
    std::uint32_t bays{1};
    float doorX{};          // The middle of its door.
    bool doorOnPlusZ{};     // Its door is in its +z wall (else its -z wall).
    bool windowsOnPlusZ{};  // Its outside wall, with the windows, is on +z.
};

struct LabFloorPlan {
    std::uint32_t floor{};
    LabRect inside;  // The floor inside its outside walls.
    // The corridor between the lines of its walls; none on deck access.
    bool corridor{false};
    float corridorZ0{};
    float corridorZ1{};
    LabRect core;  // The stairs and lifts on this floor.
    // The x of every bay edge of the long faces, ends included (outside faces).
    std::vector<float> bayLines;
    std::vector<LabUnit> units;
};

struct LabInterior {
    std::uint32_t lifts{1};
    std::vector<LabFloorPlan> floors;
};

[[nodiscard]] bool HasInterior(LabStyle style);
// The interior of a building (its params after `Clamped`); no floors for
// styles without one.
[[nodiscard]] LabInterior PlanInterior(const KitParams& params);
// Its walls, doors, stairs, lifts and floor finishes, in lot meters.
void BuildInterior(const KitParams& params, const LabInterior& interior, std::vector<KitPiece>& pieces);
// The furniture of every unit (LabInteriorRooms.cpp), with partitions
// round bathrooms and bedrooms; part of `BuildInterior` when the
// params' `ornaments` are on.
void FurnishInterior(const KitParams& params, const LabInterior& interior, std::vector<KitPiece>& pieces);

}  // namespace mechapunk
