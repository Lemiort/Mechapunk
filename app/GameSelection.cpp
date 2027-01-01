// What the player selects and where the camera goes: the click's pick,
// opening a building on its floors, the floor keys, a selection chosen in
// the inspector, and keeping in view what the camera is locked on.
#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdint>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>

#include "Game.hpp"

namespace mechapunk {

void Game::Click(double cursorX, double cursorY) {
    int windowWidth = 0;
    int windowHeight = 0;
    glfwGetWindowSize(&window_, &windowWidth, &windowHeight);
    if (windowWidth <= 0 || windowHeight <= 0) {
        return;
    }
    // Unproject the cursor to a ray through the scene.
    const Camera camera = camera_.MakeCamera(width_, height_);
    const glm::mat4 inverse =
        glm::inverse(camera.GetViewProjectionMatrix());
    const auto ndcX =
        static_cast<float>((2.0 * cursorX / windowWidth) - 1.0);
    const auto ndcY =
        static_cast<float>(1.0 - (2.0 * cursorY / windowHeight));
    glm::vec4 nearPoint = inverse * glm::vec4{ndcX, ndcY, -1.0F, 1.0F};
    glm::vec4 farPoint = inverse * glm::vec4{ndcX, ndcY, 1.0F, 1.0F};
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;
    const Ray ray{.origin = glm::vec3(nearPoint),
                  .direction = glm::normalize(glm::vec3(farPoint) -
                                              glm::vec3(nearPoint))};

    const auto pick = city_.PickAt(ray);
    const bool quick = glfwGetTime() - worldClickAt_ < kWorldDoubleClickSeconds;
    if (const auto car = SelectedCar(selection_); car && quick && pick && (pick->car == car || pick->robot.IsValid())) {
        // The second of two quick clicks on a car, be it through a window on a
        // rider, who can be met now: looks at the car. REQ-345
        jumpToCar_ = car;
        worldClickAt_ = glfwGetTime();
    } else if (!pick) {
        selection_ = {};
    } else if (pick->robot.IsValid()) {
        // Clicking the selected robot again quickly looks at it.
        if (pick->robot == selection_.robot && quick) {
            jumpTo_ = pick->robot;
        }
        worldClickAt_ = glfwGetTime();
        selection_ = AfterClick(selection_, *pick);
    } else if (pick->car) {
        // REQ-342
        worldClickAt_ = glfwGetTime();
        selection_ = AfterClick(selection_, *pick);
        OpenStationOf(selection_);
    } else if (pick->room.IsValid() || pick->building == selection_.building) {
        selection_ = AfterClick(selection_, *pick);
    } else {
        OpenBuilding(pick->building);
    }
}

void Game::OpenBuilding(sim::EntityId building) {
    // Habitats open on their first apartment floor, above the stores.
    const sim::Building* found = city_.City().FindBuilding(building);
    const bool habitat =
        found != nullptr && found->kind == sim::BuildingKind::Habitat;
    selection_ = {.building = building,
                  .floor = habitat && found->floors > 1 ? 1U : 0U};
    camera_.Focus(city_.FloorCenter(building, selection_.floor),
                  found != nullptr && !HasKit(found->style) ? kHallDistance : kInteriorDistance);
    camera_.SetPitch(kInteriorPitch);
}

void Game::ChangeFloor(int delta) {
    if (!selection_.building.IsValid()) {
        return;
    }
    const auto floors = static_cast<int>(city_.Floors(selection_.building));
    const int floor = std::clamp(static_cast<int>(selection_.floor) + delta,
                                 0, floors - 1);
    selection_.floor = static_cast<std::uint32_t>(floor);
    // The selected room may be on another floor now.
    selection_.room = {};
    selection_.box = {};
    camera_.FocusTarget(
        city_.FloorCenter(selection_.building, selection_.floor));
}

// REQ-344
void Game::OpenStationOf(Selection& selection) const {
    if (const auto car = SelectedCar(selection); car && !selection.building.IsValid()) {
        selection.building = city_.PlaceOf(*car, city_.DrawnTick()).building;
    }
}

// REQ-006
void Game::ApplySelection(const Selection& asked) {
    Selection next = asked;
    OpenStationOf(next);
    if (!next.building.IsValid()) {
        selection_ = AfterRequest(selection_, next, 0);
        return;
    }
    if (next.building != selection_.building) {
        OpenBuilding(next.building);
    }
    selection_ = AfterRequest(selection_, next, city_.Floors(next.building));
    camera_.FocusTarget(
        city_.FloorCenter(selection_.building, selection_.floor));
}

// REQ-351
void Game::ToggleSkip() {
    if (host_.IsSkipping()) {
        host_.CancelSkip();
    } else {
        host_.SkipToNextEvent(selection_.robot);  // Nothing for no robot.
    }
}

void Game::KeepLockedInView(const WorldFrame& frame, double renderTick) {
    if (const auto car = SelectedCar(selection_)) {
        // REQ-344
        selection_ = followedFloor_.After(selection_, city_.PlaceOf(*car, renderTick), renderTick);
        return;
    }
    const RobotFrame* robot =
        SimulationHost::FindRobot(frame, selection_.robot);
    if (robot == nullptr) {
        cameraLocked_ = false;
        return;
    }
    // REQ-340
    if (const auto place = city_.PlaceOf(*robot, renderTick)) {
        selection_ = followedFloor_.After(selection_, *place, renderTick);
    }
}

}  // namespace mechapunk
