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
    // A train's Look at was pressed: the camera moves to its car once.
    std::optional<TrainCar> jumpToTrain;
    // The robot's skip button was pressed: to its next event, or stop skipping.
    // The selection stays as it is.
    bool toggleSkip{false};
    // A station's Look at was pressed: the camera moves to its platforms.
    std::optional<std::uint32_t> jumpToStation;
};

// Draws the inspector window for the selected building, room or robot with
// Dear ImGui. Names, rooms and floors in it are clickable: the result is the
// selection the player asked for, or an empty selection when the window was
// closed. Nothing when the selection should stay as it is. `cameraLocked` is the
// lock of the camera on the selected robot or car (REQ-345).
[[nodiscard]] std::optional<InspectorRequest> DrawInspector(
    const Selection& selection, const WorldFrame& frame, const CityView& city,
    const SimulationHost& host, bool& cameraLocked);

// Draws the gang detail page in the inspector.
[[nodiscard]] std::optional<InspectorRequest> DrawGangPage(
    const Selection& selection, const WorldFrame& frame, const CityView& city);

}  // namespace mechapunk
