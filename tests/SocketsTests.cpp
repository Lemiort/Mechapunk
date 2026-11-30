// Sockets (app/Sockets.hpp): a child attached to a prop moves, turns and tilts
// with it.
#include <gtest/gtest.h>

#include <glm/geometric.hpp>

#include "Sockets.hpp"

using mechapunk::PropFrame;
using mechapunk::Socket;

TEST(Sockets, ALevelFrameKeepsItsAxes) {
    const PropFrame frame{.origin = {1.0F, 2.0F, 3.0F}, .forward = {0.0F, 0.0F, 1.0F}};
    const glm::vec3 at = frame.At({1.0F, 2.0F, 3.0F}, 1.0F);
    EXPECT_NEAR(at.x, 2.0F, 1e-5F);
    EXPECT_NEAR(at.y, 4.0F, 1e-5F);
    EXPECT_NEAR(at.z, 6.0F, 1e-5F);
    EXPECT_NEAR(frame.YawDegrees(), 0.0F, 1e-4F);
    EXPECT_NEAR(frame.TiltDegrees(), 0.0F, 1e-4F);
}

TEST(Sockets, AChildOnAClimbingCarClimbsWithIt) {
    // Up a 1 in 4 ramp heading east.
    const PropFrame car{.origin = {0.0F, 10.0F, 0.0F}, .forward = glm::normalize(glm::vec3{4.0F, 1.0F, 0.0F})};
    // A light at the car's nose, 6.5 m ahead: on the ramp, not level with the middle.
    const PropFrame light = car.Attach(Socket{.offset = {0.0F, 0.0F, 6.5F}}, 1.0F);
    EXPECT_NEAR(light.origin.y, 10.0F + (6.5F / std::sqrt(17.0F)), 1e-4F);
    EXPECT_GT(light.origin.x, 6.0F);
    // A cab 0.45 m above the floor stands square to the floor: leaning back.
    const glm::vec3 cab = car.At({0.0F, 0.45F, 0.0F}, 1.0F);
    EXPECT_LT(cab.x, 0.0F);
    EXPECT_NEAR(glm::dot(cab - car.origin, car.forward), 0.0F, 1e-5F);
    // The model's nose tilts up: SubmitModel's tilt is negative.
    EXPECT_LT(car.TiltDegrees(), -10.0F);
    EXPECT_NEAR(car.YawDegrees(), 90.0F, 1e-3F);
    // The tail lights face back, down the ramp.
    const PropFrame tail = car.Attach(Socket{.offset = {0.0F, 0.0F, -6.5F}, .facesBack = true}, 1.0F);
    EXPECT_LT(tail.forward.y, 0.0F);
    EXPECT_GT(tail.TiltDegrees(), 10.0F);
}
