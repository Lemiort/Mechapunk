#pragma once

#include <array>
#include <cstdint>

#include <optional>

#include "CityView.hpp"
#include "SimulationHost.hpp"

namespace mechapunk {

// What the player asked for in the inspector.
struct InspectorRequest {
    Selection selection;
    // A robot's name was double-clicked, or Look at pressed: move the camera
    // to the selected robot.
    bool jumpToRobot{false};
    // A train's Look at was pressed: the camera moves to train `[1]` of line
    // `[0]` and rides along with it until the camera is moved.
    std::optional<std::array<std::uint32_t, 2>> jumpToTrain;
    // A station's Look at was pressed: the camera moves to its platforms.
    std::optional<std::uint32_t> jumpToStation;
};

// Draws the inspector window for the selected building, room or robot with
// Dear ImGui. Names, rooms and floors in it are clickable: the result is the
// selection the player asked for, or an empty selection when the window was
// closed. Nothing when the selection should stay as it is. `following` is the
// Follow toggle of the selected robot.
[[nodiscard]] std::optional<InspectorRequest> DrawInspector(
    const Selection& selection, const WorldFrame& frame, const CityView& city,
    const SimulationHost& host, bool& following);

// Draws the gang detail page in the inspector.
[[nodiscard]] std::optional<InspectorRequest> DrawGangPage(
    const Selection& selection, const WorldFrame& frame, const CityView& city);

}  // namespace mechapunk
