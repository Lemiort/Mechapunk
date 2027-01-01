#pragma once

// Where a train and its cars are drawn. Namespace types, so that RouteWalks.hpp
// and the view share them without a CityView, which needs a renderer to exist.
// World units, y up from the street.

#include <array>

#include <glm/ext/vector_float3.hpp>

#include "Selection.hpp"

namespace mechapunk {

struct CarPose {
    glm::vec3 position;
    glm::vec3 forward;
};

struct TrainPose {
    glm::vec3 position;
    glm::vec3 forward;
    // Each car's middle and the way it faces, in the order of kCarOffsets
    // (the one behind the train's middle first): on a curve they follow
    // the track rather than the train's middle.
    std::array<CarPose, 2> cars{};
};

// The box a car's models fill, in its own axes, in meters from the middle of
// its floor on the track; the metro's, when no other is given.
struct CarBox {
    glm::vec3 low{-1.45F, 0.0F, -6.55F};
    glm::vec3 high{1.45F, 4.0F, 6.55F};
};

// A car of the last picture, for a click to meet.
// REQ-342
struct DrawnCar {
    TrainCar car;
    CarPose pose;
    CarBox box{};
};

}  // namespace mechapunk
