#pragma once

// The points of a robot's route that come from the guideway and from the cars
// of a train: a platform's frame, the stairs at both of its ends, where a rider
// waits on the platform, where it stands in a car and the pair of door points
// it steps through. Written as free functions over plain data - the saved city
// and its guideway, a platform index, a car's pose, the view's constants - so
// the route code (CityRoutes.cpp) and the layout tests can pick the points of
// a step without a CityView, which needs a renderer before it can exist at all.
// CityView's members stay thin wrappers over these, so the drawing of stations,
// trains and riders is unchanged by the move.
//
// Positions are world units: kUnitsPerMeter (0.05) of a meter per unit, y up
// from the street; the saved geometry is in whole millimetres (Guideway.hpp).
// A platform's frame gives the way along its track and the way out from the
// track to the platform, which is the side its stairs stand on.

#include <utility>

#include <glm/geometric.hpp>

#include "CityViewInternal.hpp"
#include "CityMetroInternal.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk {
namespace route_detail {

// Rider places inside a car: up to 4.5 m either way of its middle, 0.7 m either
// side of its centre line, on the car's floor.
constexpr float kAboardAlongMeters = 4.5F;

constexpr float kAboardSideMeters = 0.7F;

// A platform of the guideway: the pose of its segment at the platform's centre,
// its middle on the top of its track, the way along it and the way out from
// the track to it.
[[nodiscard]] inline PlatformFrame PlatformFrameOf(const sim::City& city,
                                                   std::uint32_t platform) {
    const sim::Platform& saved = city.guideway.platforms.at(platform);
    const sim::TrackPose pose =
        sim::PoseAt(city.guideway, {.segment = saved.segment, .forward = true},
                    static_cast<double>(saved.centerMm));
    vec3 along{static_cast<float>(pose.dx), 0.0F, static_cast<float>(pose.dz)};
    along = glm::length(along) > 0.0F ? glm::normalize(along) : vec3{1.0F, 0.0F, 0.0F};
    const vec3 middle{static_cast<float>(pose.x), static_cast<float>(pose.y),
                      static_cast<float>(pose.z)};
    return {.middle = middle * kS,
            .along = along,
            .out = RightOf(along) * static_cast<float>(saved.side)};
}

// The stairs at one end of a platform (`end` is -1 or +1 along it): the top
// beside the platform's edge, the bottom on the pavement past its end, a step
// of 1.5 m for each meter they climb, kStairsAcross out from the track.
[[nodiscard]] inline Stairs StairsOf(const sim::City& city, std::uint32_t platform,
                                      float end) {
    const PlatformFrame frame = PlatformFrameOf(city, platform);
    const float height = frame.middle.y;
    const vec3 base = vec3{frame.middle.x, 0.0F, frame.middle.z} +
                      (frame.out * (kStairsAcross - (kTrackOffset * kS)));
    const vec3 top = base + (frame.along * (end * kPlatformHalfLength * kS)) +
                     vec3{0.0F, height, 0.0F};
    return {.top = top,
            .bottom = base + (frame.along * (end * ((kPlatformHalfLength * kS) + (1.5F * height)))) +
                      vec3{0.0F, kStreetHeight, 0.0F}};
}

// The end of a platform whose stairs come down nearer a point: a rider going
// to or from the street, or changing lines at the station's corner, uses it.
[[nodiscard]] inline float NearerEnd(const sim::City& city, std::uint32_t platform,
                                     vec3 point) {
    return glm::distance(StairsOf(city, platform, -1.0F).bottom, point) <
                   glm::distance(StairsOf(city, platform, 1.0F).bottom, point)
               ? -1.0F
               : 1.0F;
}

// Where a robot waits for its train: somewhere along the platform under its
// canopy, clear of the track edge and of the platform's outer edge, spread
// by the hash of its id.
[[nodiscard]] inline vec3 PlatformSpot(sim::EntityId robot, const sim::City& city,
                                       std::uint32_t platform) {
    const PlatformFrame frame = PlatformFrameOf(city, platform);
    const std::uint64_t hash = robot.value * 2654435761ULL;
    const float along = ((static_cast<float>(hash & 0xFFU) / 255.0F) * 2.0F - 1.0F) * 11.0F;
    const float across = kPlatformInner + 0.6F +
                         ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) *
                          (kPlatformOuter - kPlatformInner - 1.0F)) -
                         kTrackOffset;
    return frame.middle + (frame.along * (along * kS)) + (frame.out * (across * kS));
}

// The car a rider rides: by the hash of its id, until step O8 books which car,
// which place and which door; one robot's place and its door are in one car.
[[nodiscard]] inline const CarPose& RiderCar(sim::EntityId robot,
                                             const TrainPose& train) {
    return train.cars.at((robot.value * 0x9E3779B97F4A7C15ULL) & 1U);
}

// Where a rider stands aboard: on the car's floor, within kAboardAlongMeters
// of its middle and kAboardSideMeters to either side, spread by its own id.
[[nodiscard]] inline vec3 PlaceAboard(sim::EntityId robot, const CarPose& car) {
    const std::uint64_t hash = robot.value * 0x9E3779B97F4A7C15ULL;
    const float along =
        ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) * 2.0F - 1.0F) * kAboardAlongMeters;
    const float side = ((hash >> 16U) & 1U) != 0 ? kAboardSideMeters : -kAboardSideMeters;
    return car.position + (car.forward * (along * kS)) +
           (RightOf(car.forward) * (side * kS)) + vec3{0.0F, kCarFloorMeters * kS, 0.0F};
}

// The outside and the inside of the car's door on the side a point is on: the
// two steps of getting on or off, outside on the platform side of the car's
// wall and inside at its floor.
[[nodiscard]] inline std::pair<vec3, vec3> DoorFor(const CarPose& car, vec3 from) {
    const vec3 right = RightOf(car.forward);
    const float side = glm::dot(from - car.position, right) >= 0.0F ? 1.0F : -1.0F;
    const vec3 floor{0.0F, kCarFloorMeters * kS, 0.0F};
    return {car.position + (right * (side * kDoorOutsideMeters * kS)),
            car.position + (right * (side * kDoorInsideMeters * kS)) + floor};
}

}  // namespace route_detail
}  // namespace mechapunk
