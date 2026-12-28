#pragma once

// The detours a way takes round the walls of a floor (task S6, steps S6d and
// S6f), for PlanWays.cpp's ways out: in the plan's raw metres, on one floor.

#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// Whether the segment from a to b crosses the footprint of the box between
// (x0, z0) and (x1, z1), shrunk by a centimeter: a way may run close to a
// wall but never through one.
[[nodiscard]] bool CrossesBox(glm::vec3 a, glm::vec3 b, float x0, float x1, float z0, float z1);

// What a way across the floor must round, of the floor's units but
// `except`, standing in `r`: a closed room whole, an open zone's
// chest-height walls.
[[nodiscard]] std::vector<LabRect> WallsIn(const LabFloorPlan& plan, const LabRect& r,
                                           const LabUnit* except);

// What lies within the floor's bounds but is no floor of it (the steps of a
// stepped tower): a way across the floor goes round these too. REQ-317
[[nodiscard]] std::vector<LabRect> VoidsIn(const LabFloorPlan& plan);

// The stops a way from `spot` to `door` takes round `walls` inside `r`,
// `passes` extra nodes it may step through; nothing where the direct line is
// clear or no chain of legs clears the walls.
[[nodiscard]] std::vector<glm::vec3> StopsRound(glm::vec3 spot, glm::vec3 door, const LabRect& r,
                                                const std::vector<LabRect>& walls,
                                                std::span<const glm::vec3> passes);

// The stops a way from `spot` to `door` takes through its unit's own walls
// and `others`, the walls of other units standing in it (`WallsIn`).
[[nodiscard]] std::vector<glm::vec3> StopsInsideUnit(glm::vec3 spot, glm::vec3 door,
                                                     const LabUnit& unit,
                                                     std::span<const LabRect> others = {});

// The stops out of an office zone cut into rooms, from `spot` through its
// room's door and the corridors to the open floor; without a spot, the one
// stop outside the rooms' way out nearest `toward`.
[[nodiscard]] std::vector<glm::vec3> StopsThroughOffices(const std::optional<glm::vec3>& spot, const LabUnit& unit,
                                                         glm::vec3 toward);

}  // namespace mechapunk
