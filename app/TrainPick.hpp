#pragma once

// REQ-342
// A metro car as a click meets it, and which of a train's two cars is which.
// Plain geometry and timetable, so the tests read it without a window.

#include <cstddef>
#include <cstdint>
#include <optional>

#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "LotBox.hpp"
#include "Sockets.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Metro.hpp"

namespace mechapunk {

// The box a car's models fill, from the middle of its floor on the track.
inline constexpr glm::vec3 kCarBoxLow{-1.45F, 0.0F, -6.55F};
inline constexpr glm::vec3 kCarBoxHigh{1.45F, 4.0F, 6.55F};

// A point of the world in a car's own axes, in meters.
[[nodiscard]] inline glm::vec3 InCarAxes(glm::vec3 point, const PropFrame& car, float unit) {
    const glm::vec3 offset = (point - car.origin) / unit;
    return {glm::dot(offset, car.Side()), glm::dot(offset, car.Up()), glm::dot(offset, car.forward)};
}

[[nodiscard]] inline bool InsideCar(glm::vec3 point, const PropFrame& car, float unit) {
    const glm::vec3 at = InCarAxes(point, car, unit);
    return at.x >= kCarBoxLow.x && at.x <= kCarBoxHigh.x && at.y >= kCarBoxLow.y && at.y <= kCarBoxHigh.y &&
           at.z >= kCarBoxLow.z && at.z <= kCarBoxHigh.z;
}

// How far along the ray, in world units, a car is met; none when it is missed.
[[nodiscard]] inline std::optional<float> EntryOfCar(const Ray& ray, const PropFrame& car, float unit) {
    const Ray turned{.origin = InCarAxes(ray.origin, car, unit),
                     .direction = {glm::dot(ray.direction, car.Side()), glm::dot(ray.direction, car.Up()),
                                   glm::dot(ray.direction, car.forward)}};
    const std::optional<float> meters = EntryOf(turned, {.minimum = kCarBoxLow, .maximum = kCarBoxHigh});
    return meters ? std::optional{*meters * unit} : std::nullopt;
}

// Whether a train comes to its first platform against the way its runs start:
// then its depot's track ends by the first piece of its cycle, driven backward.
[[nodiscard]] inline bool ComesOutBackward(const sim::TransitLine& line) {
    if (line.fromDepot.empty() || line.fromDepot.front().empty() || line.stops.empty()) {
        return false;
    }
    const sim::TrackMove& last = line.fromDepot.front().back();
    const sim::TrackMove& first = line.cycle.at(line.stops.front().move);
    return last.segment == first.segment && last.forward != first.forward;
}

// The number (TrainCar::car) of the car ahead: 0 as the train leaves its depot,
// and the other one after every reversal it has passed. A cycle has as many
// reversals at one end as at the other, so each run starts with the same car
// ahead; into its depot the train is driven from its other end.
[[nodiscard]] inline std::uint32_t AheadCar(const sim::City& city, const sim::TrainState& train) {
    if (train.phase != sim::TrainState::Phase::Running) {
        return train.phase == sim::TrainState::Phase::EnteringDepot ? 1 : 0;
    }
    std::uint32_t turns = train.turned ? 1 : 0;
    if (train.line < city.lines.size()) {
        turns += ComesOutBackward(city.lines[train.line]) ? 1 : 0;
        for (const sim::LineStop& stop : city.lines[train.line].stops) {
            turns += stop.platform == sim::kNoPlatform && stop.move < train.move ? 1 : 0;
        }
    }
    return turns % 2;
}

// Where `TrainPose::cars` has the car numbered `car`: the one ahead is last.
[[nodiscard]] constexpr std::size_t PosedIndex(std::uint32_t car, std::uint32_t ahead) {
    return car == ahead ? 1 : 0;
}

}  // namespace mechapunk
