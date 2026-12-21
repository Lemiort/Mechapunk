// What the player selects and where the camera goes: the click's pick,
// opening a building on its floors, the floor keys, a selection chosen in
// the inspector, and keeping the followed robot in view.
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
    if (!pick) {
        selection_ = {};
    } else if (pick->robot.IsValid()) {
        // Clicking the selected robot again quickly looks at it.
        if (pick->robot == selection_.robot &&
            glfwGetTime() - worldClickAt_ < kWorldDoubleClickSeconds) {
            jumpTo_ = pick->robot;
        }
        worldClickAt_ = glfwGetTime();
        selection_.robot = pick->robot;
        selection_.room = {};
        selection_.organization = {};
    } else if (pick->room.IsValid()) {
        selection_.room = pick->room;
        selection_.robot = {};
        selection_.organization = {};
    } else if (pick->building != selection_.building) {
        OpenBuilding(pick->building);
    } else {
        selection_.room = {};
        selection_.robot = {};
        selection_.organization = {};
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
                  kInteriorDistance);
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
    camera_.FocusTarget(
        city_.FloorCenter(selection_.building, selection_.floor));
}

// REQ-006
void Game::ApplySelection(const Selection& next) {
    if (next.organization.IsValid() && !next.robot.IsValid() &&
        !next.room.IsValid() && !next.building.IsValid()) {
        selection_.organization = next.organization;
        selection_.robot = {};
        selection_.room = {};
        // A page selected in place names no gang and no project, so neither
        // page is what the player is looking at any more.
        selection_.gang = {};
        selection_.project = {};
        return;
    }
    if (!next.building.IsValid()) {
        selection_ = next;
        selection_.organization = {};
        return;
    }
    if (next.building != selection_.building) {
        OpenBuilding(next.building);
    }
    const std::uint32_t floors = city_.Floors(next.building);
    selection_.floor = std::min(next.floor, floors > 0 ? floors - 1 : 0);
    selection_.room = next.room;
    selection_.robot = next.robot;
    selection_.organization = {};
    // OpenBuilding replaced the whole selection, so the gang has to be
    // put back: a gang link names its turf to move the camera and the
    // gang to choose the page, and both must survive. A project link
    // names its building and the project the same way.
    selection_.gang = next.gang;
    selection_.project = next.project;
    camera_.FocusTarget(
        city_.FloorCenter(selection_.building, selection_.floor));
}

void Game::KeepFollowedRobotInView(const WorldFrame& frame) {
    const RobotFrame* robot =
        SimulationHost::FindRobot(frame, selection_.robot);
    if (robot == nullptr) {
        following_ = false;
        return;
    }
    if (robot->activity == sim::RobotActivity::Walking) {
        if (selection_.building.IsValid()) {
            selection_ = {.robot = selection_.robot};
        }
        return;
    }
    const auto room = city_.Rooms().Find(robot->location);
    if (room && (selection_.building != room->building->id ||
                 selection_.floor != room->room->floor)) {
        selection_ = {.building = room->building->id,
                      .floor = room->room->floor,
                      .robot = selection_.robot};
    }
}

}  // namespace mechapunk
