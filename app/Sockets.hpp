#pragma once

// Props drawn together as one body: a parent's frame (where it stands and the
// way it faces, climbing or falling with a ramp) and sockets in it, points in
// the parent's own axes where a child is attached - a car's headlights, its
// doors, the cab its driver stands in. A child drawn at a socket moves, turns
// and tilts with its parent, so nothing floats off a car on a ramp or a curve.
//
// Axes of a frame, as a prop model is built: x the model's +x (the left of the
// way it faces), y up, z the way it faces; socket offsets in meters.

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace mechapunk {

struct Socket {
    glm::vec3 offset{0.0F};
    // A child that faces the parent's back (tail lights, the rear cab).
    bool facesBack{false};
};

struct PropFrame {
    glm::vec3 origin{0.0F};
    // Unit; its y is the climb.
    glm::vec3 forward{0.0F, 0.0F, 1.0F};

    // The model's +x: level, across the way it faces.
    [[nodiscard]] glm::vec3 Side() const {
        const glm::vec3 level{forward.z, 0.0F, -forward.x};
        const float length = glm::length(level);
        return length > 0.0F ? level / length : glm::vec3{1.0F, 0.0F, 0.0F};
    }
    // Up from its floor: tilted back as the frame climbs.
    [[nodiscard]] glm::vec3 Up() const { return glm::normalize(glm::cross(forward, Side())); }
    // A point given in the frame's axes, `unit` world units to the meter.
    [[nodiscard]] glm::vec3 At(glm::vec3 offset, float unit) const {
        return origin + (((Side() * offset.x) + (Up() * offset.y) + (forward * offset.z)) * unit);
    }
    // What SubmitModel takes: a turn about y, then a tilt about the model's x
    // (positive tilts its nose down).
    [[nodiscard]] float YawDegrees() const { return glm::degrees(std::atan2(forward.x, forward.z)); }
    [[nodiscard]] float TiltDegrees() const {
        return -glm::degrees(std::asin(glm::clamp(forward.y, -1.0F, 1.0F)));
    }
    // The frame of a child attached at a socket.
    [[nodiscard]] PropFrame Attach(const Socket& socket, float unit) const {
        return {.origin = At(socket.offset, unit), .forward = socket.facesBack ? -forward : forward};
    }
};

}  // namespace mechapunk
