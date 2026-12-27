#pragma once

// REQ-260
// The viewer's list of objects and the choices of the one picked.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "LevelInfo.hpp"
#include "ObjectList.hpp"
#include "ObjectView.hpp"

namespace mechapunk {

struct ListState {
    std::array<char, 64> filter{};
    bool hideUnused{false};
};

// How a building stands (data-model.md "State").
enum class BuildingStage : std::uint8_t { Finished, Open, Site };
struct BuildingState {
    BuildingStage stage{BuildingStage::Finished};
    int openFloor{};
    int siteFloors{1};  // Floors standing of a site.
};

// The switch for levels of detail, at the same place; the key L goes to the
// next. True when the choice changed.
[[nodiscard]] bool LevelPanel(int& held, const LevelInfo& info);

// The window of the list, by group; the object clicked, else null.
[[nodiscard]] const Object* ObjectListPanel(ListState& state, const Object* shown, const std::string& note);
// What the picked object is and its choices, inside the list's window; true
// when a choice changed.
[[nodiscard]] bool ObjectStatePanel(const Object& object, ObjectState& state, glm::vec3 sizeMeters);
// A building's choices, at the same place: finished, open at one of
// `topFloor` floors, or going up with up to `floors` standing.
[[nodiscard]] bool BuildingStatePanel(BuildingState& state, int topFloor, int floors, glm::vec3 sizeMeters);

}  // namespace mechapunk
