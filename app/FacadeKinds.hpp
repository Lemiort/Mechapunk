#pragma once

// REQ-285
// The outside walls of a building as rectangles of window cells, each of a
// kind that shares one facade tile (specs/005-building-lod/data-model.md "Tile"),
// and which cell every window pane lies in. Read from the same plan and pieces
// the full building is drawn from, so a simple building has its walls where the
// real one has them. Plain data; lengths in metres, centred on the lot, as the
// pieces are.

#include <compare>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "InteriorWindows.hpp"

namespace mechapunk {

// What decides how a stretch of wall looks.
struct FacadeKind {
    LabStyle style{LabStyle::Dorm};
    FacadeKit kit{FacadeKit::Punched};
    HomeWindow window{HomeWindow::FromSeed};  // For the cyberpunk homes only.
    WindowRoom room{WindowRoom::Empty};       // Behind the panes; Empty without any.
    MassKind block{MassKind::Block};
    bool walkway{false};    // The side with the open walkways of deck access.
    bool shopfront{false};  // Street glass on the ground floor.
    bool glazed{false};     // Has panes in window cells.

    auto operator<=>(const FacadeKind&) const = default;
};

struct FacadeWall {
    FacadeKind kind;
    // The wall's lower corners, left and right as seen from outside.
    glm::vec3 left{0.0F};
    glm::vec3 right{0.0F};
    glm::vec3 outward{0.0F};
    std::uint32_t firstFloor{};
    std::uint32_t endFloor{};
    float floorHeight{};
    std::uint32_t cells{1};  // Window cells across; one row of them a floor.
};

// A pane's place: the cell of its wall, counted from the left and from the
// wall's first floor, and its number in the cell, from the left.
struct WallPane {
    std::uint32_t piece{};  // Which of the pieces it is.
    std::uint32_t wall{};
    std::uint32_t column{};
    std::uint32_t row{};
    std::uint32_t number{};
};
inline constexpr std::uint32_t kPanesPerCell = 4;

struct Facades {
    std::vector<FacadeWall> walls;
    std::vector<WallPane> panes;
    // Panes that are drawn by themselves: which pieces they are. Those on no
    // outside wall, such as roof lights, and those of walkway sides, whose
    // doors and windows follow the flats and not the bays.
    std::vector<std::uint32_t> loosePanes;
};

// `pieces` are GenerateBuilding's for the same params; `room` gives the room
// behind the windows of a floor.
[[nodiscard]] Facades FacadesOf(const KitParams& params, std::span<const KitPiece> pieces,
                                const std::function<WindowRoom(std::uint32_t)>& room);

}  // namespace mechapunk
