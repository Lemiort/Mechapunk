#pragma once

// The plain data of a line drawing (LabLines.hpp): its vertices and the
// boxes that hide lines behind them. Apart from LabLines, so code with no
// OpenGL (the city's navigation lines, CityNavigation.cpp) can make them.

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

struct LabBox {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
};

struct LabVertex {
    glm::vec3 position{0.0F};
    glm::vec3 color{1.0F};
};

}  // namespace mechapunk
