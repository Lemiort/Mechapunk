#pragma once

// REQ-155
// The metro car as drawn (task T, step T3): the meshes of the car's models
// (assets/forma/metro_*.forma, exported to assets/models/metro by task T1),
// what each is painted, and where each stands on a posed car - the shell and
// its parts on the car's frame, the door leaves sliding in the openings, a
// seat at each seated place and the lamps at the cab. Geometry only, so the
// tests read it without a renderer; the city view loads the meshes and
// submits the draws (CityTrains.cpp).
//
// One model makes both cars: its cab is at the model's +z, and the car behind
// in a train (`TrainPose::cars` front, kCarOffsets) is drawn turned half
// round, so each end of the train is a cab.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Bounds.hpp"
#include "Finish.hpp"
#include "Sockets.hpp"
#include "Transform.hpp"

namespace mechapunk {

enum class TrainPiece : std::uint8_t {
    Body,
    Mask,
    Underframe,
    Interior,
    Poles,
    Lights,
    Glass,
    Door,
    DoorGlass,
    Seat,
    Headlights,
    TailLights,
    Wheels,
    Gangway,
    Count
};
inline constexpr std::size_t kTrainPieces = static_cast<std::size_t>(TrainPiece::Count);

// The model a piece is drawn with: "metro_body" for
// assets/models/metro/metro_body.obj.
[[nodiscard]] const char* TrainPieceName(TrainPiece piece);

// What a piece is painted: a colour, a glow (black for none), whether it
// is glass, drawn see-through, and its finish.
struct TrainPieceLook {
    glm::vec3 color{0.0F};
    glm::vec3 glow{0.0F};
    bool glass{false};
    Finish finish{Finish::Satin};
    Pattern pattern{Pattern::None};
};
[[nodiscard]] TrainPieceLook TrainPieceLookOf(TrainPiece piece);

// Door leaves: two to a door, 0.65 m each, standing in the shell's opening
// 1.405 m out from the car's middle line. They are plug doors: over the first
// kPlugShare of their opening each leaf pushes kPlugMeters out, clear of the
// car's skin, then slides 0.65 m along the outside of the car (a slide of
// `sim::TrainState::doors` times kDoorSlideMeters in all). The lamps sit at
// the cab's end.
inline constexpr float kDoorLeafMeters = 0.65F;
inline constexpr float kDoorSlideMeters = 0.65F;
inline constexpr float kDoorPlaneMeters = 1.405F;
inline constexpr float kPlugMeters = 0.08F;
inline constexpr float kPlugShare = 0.3F;
inline constexpr float kCarEndMeters = 6.5F;
// The driver's seat in the cab (metro_interior's), from its car's middle: the
// cab is the last 1.7 m, 4.8 to 6.5 m ahead (task T, step T4).
inline constexpr float kCabSeatMeters = 5.35F;
// The running gear (after task T): a wheelset's axle 0.62 m over the deck, its
// wheels 0.42 m in radius on rails 0.2 m high; two bogies 4.4 m either side of
// the car's middle, their axles 1.1 m either side of each bogie's.
inline constexpr float kAxleMeters = 0.62F;
inline constexpr float kWheelRadiusMeters = 0.42F;
inline constexpr std::array<float, 4> kAxleAlongMeters{-5.5F, -3.3F, 3.3F, 5.5F};
// The lights: the head lamps' beam from the cab's nose, 1.6 m over the deck,
// down onto the rails kBeamMeters ahead; the saloon's lamp under its ceiling.
inline constexpr float kHeadlampMeters = 1.6F;
inline constexpr float kBeamMeters = 14.0F;
inline constexpr float kRailTopMeters = 0.2F;
inline constexpr float kSaloonLampMeters = 3.2F;

// Which lamps a car's cab shows: the head lamps at the train's driving end,
// the tail lamps at the other, none in the depot.
enum class CarLamps : std::uint8_t { None, Head, Tail };

// The lamps of a car by those of the train's front cab: the car ahead has that
// cab, the one behind the other end's.
// REQ-158
[[nodiscard]] constexpr CarLamps LampsOfCar(CarLamps front, bool ahead) {
    if (front == CarLamps::None || ahead) {
        return front;
    }
    return front == CarLamps::Head ? CarLamps::Tail : CarLamps::Head;
}

// Where a posed car's lights stand, in world units: its cab's head lamp and the
// point on the rails ahead its beam is aimed at (for the car whose cab is at
// the driving end), and the lamp in the middle of its saloon.
struct CarLights {
    glm::vec3 headlamp{0.0F};
    glm::vec3 beamTarget{0.0F};
    glm::vec3 saloon{0.0F};
};
[[nodiscard]] CarLights CarLightsOf(glm::vec3 position, glm::vec3 forward, bool turned, float unit);

// How see-through a car's glass is.
inline constexpr float kTrainGlassOpacity = 0.6F;

// One mesh to draw, in world units.
struct TrainDraw {
    TrainPiece piece{TrainPiece::Body};
    Transform transform;
};

// A posed car's draws: `position` its middle on the rail, `forward` the way
// the train faces (unit; its y is the climb), `turned` for the car whose cab
// faces back. `slideLeft` and `slideRight` are how far the leaves of the
// doors on each side (left and right of `forward`) have slid open, in
// meters; `seats` and `standing` the places as `sim::PlaceOf` reads them,
// a seat drawn at each seated one; `unit` world units to the meter.
// `rolledMeters` is how far the train has rolled along `forward`: each
// wheelset is turned that far round its axle.
[[nodiscard]] std::vector<TrainDraw> CarDraws(glm::vec3 position, glm::vec3 forward, bool turned,
                                              float slideLeft, float slideRight, CarLamps lamps,
                                              std::uint32_t seats, std::uint32_t standing,
                                              float unit, float rolledMeters = 0.0F);

// Everything a car draws is within this of the middle of its floor, and half of
// it up and down: a generous box, so a climbing car fits too.
inline constexpr float kCarReachMeters = 9.0F;
[[nodiscard]] Bounds CarBounds(glm::vec3 position, float unit);

// Where a car's copies of a piece stand with its doors closed, in meters, in
// the car's frame the way the train faces; `seats` and `standing` as CarDraws
// takes them.
[[nodiscard]] std::vector<Socket> CarPlaces(TrainPiece piece, std::uint32_t seats, std::uint32_t standing);

}  // namespace mechapunk
