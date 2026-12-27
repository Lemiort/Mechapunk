#pragma once

// REQ-260
// The viewer's list of objects and the choices of the one picked.

#include <array>
#include <string>

#include <glm/ext/vector_float3.hpp>

#include "ObjectList.hpp"
#include "ObjectView.hpp"

namespace mechapunk {

struct ListState {
    std::array<char, 64> filter{};
    bool hideUnused{false};
};

// The window of the list, by group; the object clicked, else null.
[[nodiscard]] const Object* ObjectListPanel(ListState& state, const Object* shown, const std::string& note);
// What the picked object is and its choices, inside the list's window; true
// when a choice changed.
[[nodiscard]] bool ObjectStatePanel(const Object& object, ObjectState& state, glm::vec3 sizeMeters);

}  // namespace mechapunk
