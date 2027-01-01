#pragma once

// REQ-307
// The intercity train as drawn: two cars with a cab and a long nose, one at
// either end, and two middle cars between them, in white and dark blue with a
// thin red line. Pure: plain data in meters, so that the city and the viewer
// draw the same train and tests read it without a graphics card.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "MetroDraws.hpp"
#include "ObjectDraws.hpp"
#include "TrainPose.hpp"

namespace mechapunk {

// The models, in models/intercity/; the wheels are the metro's.
enum class IntercityPiece : std::uint8_t {
    Nose,
    NoseBand,
    NoseLine,
    NoseGlass,
    NoseSeats,
    NoseUnder,
    NoseLights,
    Middle,
    MiddleBand,
    MiddleLine,
    MiddleGlass,
    MiddleSeats,
    MiddleUnder,
    MiddleLights,
    Door,
    DoorBand,
    DoorGlass,
    Lamps,
    Gangway,
    Count
};
inline constexpr std::size_t kIntercityPieces = static_cast<std::size_t>(IntercityPiece::Count);
[[nodiscard]] const char* IntercityPieceName(IntercityPiece piece);

inline constexpr float kIntercityNoseMeters = 21.0F;
inline constexpr float kIntercityMiddleMeters = 18.0F;
inline constexpr float kIntercityTrainMeters = 2.0F * (kIntercityNoseMeters + kIntercityMiddleMeters);
// Its floor over the track, and how far out its walls reach.
inline constexpr float kIntercityFloorMeters = 1.15F;
inline constexpr float kIntercityHalfWidthMeters = 1.47F;
// A door is one leaf, which pushes out of the wall and slides along it.
inline constexpr float kIntercityDoorMeters = 1.1F;

// A car: its middle, from the train's, along the way it faces.
struct IntercityCar {
    float along{};
    bool cab{};     // Whether it has one, with the nose.
    bool turned{};  // Its cab looks back.
};
// Front to back.
inline constexpr std::array<IntercityCar, 4> kIntercityCars{
    {{28.5F, true, false}, {9.0F, false, false}, {-9.0F, false, false}, {-28.5F, true, true}}};
// What a click on a car meets, its nose and all.
// REQ-344
[[nodiscard]] CarBox IntercityCarBox(std::size_t car);
// Where a car stands: its middle over the track, and the way the train faces
// there; not drawn while `hidden`.
struct IntercityPose {
    glm::vec3 position{0.0F};
    glm::vec3 forward{0.0F, 0.0F, 1.0F};
    bool hidden{false};
};
using IntercityPoses = std::array<IntercityPose, kIntercityCars.size()>;
// The cars of a train on straight track with its middle at `origin`.
[[nodiscard]] IntercityPoses PosesOnStraight(glm::vec3 origin, glm::vec3 forward);
// Where the middles of the doors are along the train, the same on both sides.
[[nodiscard]] const std::vector<float>& IntercityDoors();

// REQ-310
// A seat of a car, counted as the simulation does (kIntercitySeats): the floor
// before it, and the way one looks from it.
struct IntercitySeat {
    glm::vec3 position{0.0F};
    glm::vec3 facing{0.0F, 0.0F, 1.0F};
};
[[nodiscard]] IntercitySeat SeatOf(const IntercityPose& pose, std::size_t car, std::uint32_t place);
// From that seat out by one of the car's two doors to the side `out` points to:
// the seat, the aisle beside it, the aisle at the door, inside it and outside.
[[nodiscard]] std::vector<glm::vec3> WayOffTrain(const IntercityPose& pose, std::size_t car, std::uint32_t place,
                                                 std::uint32_t door, glm::vec3 out);

// The train on level track. Of `choice` it takes all but the number of cars.
[[nodiscard]] std::vector<ObjectDraw> IntercityDraws(const IntercityPoses& cars, const TrainChoice& choice);
// Where its lamps light from: the head lamps, and the middle cars' ceilings.
[[nodiscard]] TrainLamps IntercityLampsOf(const IntercityPoses& cars, const TrainChoice& choice);
// The same with the train's middle at `origin`, on straight track.
[[nodiscard]] std::vector<ObjectDraw> IntercityDraws(glm::vec3 origin, glm::vec3 forward, const TrainChoice& choice);
[[nodiscard]] TrainLamps IntercityLampsOf(glm::vec3 origin, glm::vec3 forward, const TrainChoice& choice);

}  // namespace mechapunk
