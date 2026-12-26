// The metro car as drawn (task T, step T3): see TrainLook.hpp.

#include "TrainLook.hpp"

#include <array>
#include <algorithm>
#include <cmath>
#include <numbers>

#include "Sockets.hpp"
#include "mechapunk/sim/Boarding.hpp"

namespace mechapunk {
namespace {

// The colours of task T's design: a yellow body, a black mask and doors,
// dark grey running gear, a grey inside with yellow poles, dark blue seats.
constexpr glm::vec3 kYellow{0.95F, 0.72F, 0.05F};
constexpr glm::vec3 kBlack{0.03F, 0.03F, 0.03F};
constexpr glm::vec3 kRunningGear{0.12F, 0.12F, 0.12F};
constexpr glm::vec3 kInside{0.45F, 0.45F, 0.45F};
constexpr glm::vec3 kSeatBlue{0.08F, 0.1F, 0.25F};
// The windows: dark tinted glass, like a real metro's.
constexpr glm::vec3 kGlassTint{0.2F, 0.27F, 0.3F};
constexpr glm::vec3 kWhite{1.0F, 1.0F, 1.0F};
constexpr glm::vec3 kRed{1.0F, 0.05F, 0.05F};
constexpr glm::vec3 kSteel{0.42F, 0.42F, 0.44F};
// The saloon's lamps: warm white, cosy in the evening.
constexpr glm::vec3 kWarmWhite{1.0F, 0.84F, 0.6F};
// Glowing parts shine as the kit's neon does.
constexpr float kGlow = 3.0F;
// The car's floor over the deck (kCarFloorMeters): a seat's and a leaf's foot.
constexpr float kFloorMeters = 1.15F;

Transform TransformOf(const PropFrame& frame, float unit) {
    return {.position = frame.origin,
            .rotationDegrees = {frame.TiltDegrees(), frame.YawDegrees(), 0.0F},
            .scale = glm::vec3(unit)};
}

}  // namespace

const char* TrainPieceName(TrainPiece piece) {
    switch (piece) {
        case TrainPiece::Body: return "metro_body";
        case TrainPiece::Mask: return "metro_mask";
        case TrainPiece::Underframe: return "metro_underframe";
        case TrainPiece::Interior: return "metro_interior";
        case TrainPiece::Poles: return "metro_poles";
        case TrainPiece::Lights: return "metro_lights_accent";
        case TrainPiece::Glass: return "metro_glass";
        case TrainPiece::Door: return "metro_door";
        case TrainPiece::DoorGlass: return "metro_door_glass";
        case TrainPiece::Seat: return "metro_seat";
        case TrainPiece::Headlights: return "metro_headlights_accent";
        case TrainPiece::TailLights: return "metro_taillights_accent";
        case TrainPiece::Wheels: return "metro_wheelset";
        case TrainPiece::Gangway: return "metro_gangway";
        case TrainPiece::Count: break;
    }
    return "";
}

TrainPieceLook TrainPieceLookOf(TrainPiece piece) {
    switch (piece) {
        // Lacquered outside, worn inside, bare steel where it rolls.
        case TrainPiece::Body: return {.color = kYellow, .finish = Finish::CarPaint};
        case TrainPiece::Poles: return {.color = kYellow};
        case TrainPiece::Mask:
        case TrainPiece::Door: return {.color = kBlack, .finish = Finish::Lacquer};
        case TrainPiece::Underframe:
        case TrainPiece::Gangway: return {.color = kRunningGear, .finish = Finish::Matte};
        case TrainPiece::Interior: return {.color = kInside};
        case TrainPiece::Seat: return {.color = kSeatBlue};
        case TrainPiece::Glass:
        case TrainPiece::DoorGlass: return {.color = kGlassTint, .glass = true, .finish = Finish::Gloss};
        case TrainPiece::Wheels: return {.color = kSteel, .finish = Finish::Metal};
        case TrainPiece::Lights: return {.color = kWarmWhite, .glow = kWarmWhite * kGlow, .finish = Finish::Gloss};
        case TrainPiece::Headlights: return {.color = kWhite, .glow = kWhite * kGlow, .finish = Finish::Gloss};
        case TrainPiece::TailLights: return {.color = kRed, .glow = kRed * kGlow, .finish = Finish::Gloss};
        case TrainPiece::Count: break;
    }
    return {};
}

CarLights CarLightsOf(glm::vec3 position, glm::vec3 forward, bool turned, float unit) {
    const PropFrame car{.origin = position, .forward = forward};
    const PropFrame shell = car.Attach(Socket{.facesBack = turned}, unit);
    return {.headlamp = shell.At({0.0F, kHeadlampMeters, kCarEndMeters + 0.1F}, unit),
            .beamTarget = shell.At({0.0F, kRailTopMeters, kCarEndMeters + kBeamMeters}, unit),
            .saloon = car.At({0.0F, kSaloonLampMeters, 0.0F}, unit)};
}

std::vector<TrainDraw> CarDraws(glm::vec3 position, glm::vec3 forward, bool turned,
                                float slideLeft, float slideRight, CarLamps lamps,
                                std::uint32_t seats, std::uint32_t standing, float unit,
                                float rolledMeters) {
    std::vector<TrainDraw> draws;
    // The car's frame the way the train faces: the doors and the places are
    // given in it (`sim::PlaceOf`: along ahead, across to the right); the
    // model's +x is its left (Sockets.hpp).
    const PropFrame car{.origin = position, .forward = forward};
    // The shell's frame: the model's cab toward its +z, so the turned car's
    // faces back.
    const PropFrame shell = car.Attach(Socket{.facesBack = turned}, unit);
    for (const TrainPiece piece : {TrainPiece::Body, TrainPiece::Mask, TrainPiece::Underframe,
                                   TrainPiece::Interior, TrainPiece::Poles, TrainPiece::Lights,
                                   TrainPiece::Glass, TrainPiece::Gangway}) {
        draws.push_back({.piece = piece, .transform = TransformOf(shell, unit)});
    }
    // The wheelsets, in the car's frame the way the train faces: rolling
    // ahead turns a wheel's top ahead, about the axle (the model's x).
    const float spin = static_cast<float>(
        std::fmod(static_cast<double>(rolledMeters) / kWheelRadiusMeters, 2.0 * std::numbers::pi));
    for (const float along : kAxleAlongMeters) {
        Transform wheels = TransformOf(car.Attach(Socket{.offset = {0.0F, kAxleMeters, along}}, unit), unit);
        wheels.rotationDegrees.x += glm::degrees(spin);
        draws.push_back({.piece = TrainPiece::Wheels, .transform = wheels});
    }
    if (lamps != CarLamps::None) {
        draws.push_back({.piece = lamps == CarLamps::Head ? TrainPiece::Headlights : TrainPiece::TailLights,
                         .transform = TransformOf(shell, unit)});
    }
    // Two leaves to a door: each pushes out of the opening, then slides away
    // from the door's middle along the outside of the car.
    for (const float side : {-1.0F, 1.0F}) {  // -1 the left, +1 the right
        const float open = std::clamp((side < 0.0F ? slideLeft : slideRight) / kDoorSlideMeters, 0.0F, 1.0F);
        const float out = kPlugMeters * std::min(open / kPlugShare, 1.0F);
        const float slide = kDoorSlideMeters * std::max(0.0F, (open - kPlugShare) / (1.0F - kPlugShare));
        for (const float door : {-1.0F, 1.0F}) {
            const float middle = door * static_cast<float>(sim::kDoorAlongMm) * 0.001F;
            for (const float leaf : {-1.0F, 1.0F}) {
                const float along = middle + (leaf * ((kDoorLeafMeters * 0.5F) + slide));
                const PropFrame frame = car.Attach(
                    Socket{.offset = {-side * (kDoorPlaneMeters + out), kFloorMeters, along}}, unit);
                draws.push_back({.piece = TrainPiece::Door, .transform = TransformOf(frame, unit)});
                draws.push_back({.piece = TrainPiece::DoorGlass, .transform = TransformOf(frame, unit)});
            }
        }
    }
    // A seat at each seated place, its back to the nearer wall: the seat's
    // front is its +x, the car's left, so a seat on the left wall is turned.
    for (std::uint32_t place = 0; place < seats; ++place) {
        const sim::PlacePoint point = sim::PlaceOf(place, seats, standing);
        const float across = static_cast<float>(point.acrossMm) * 0.001F;
        const float along = static_cast<float>(point.alongMm) * 0.001F;
        const PropFrame frame = car.Attach(
            Socket{.offset = {-across, kFloorMeters, along}, .facesBack = across < 0.0F}, unit);
        draws.push_back({.piece = TrainPiece::Seat, .transform = TransformOf(frame, unit)});
    }
    return draws;
}

Bounds CarBounds(glm::vec3 position, float unit) {
    const glm::vec3 reach{kCarReachMeters, kCarReachMeters * 0.5F, kCarReachMeters};
    const glm::vec3 middle = position + (glm::vec3{0.0F, 2.0F, 0.0F} * unit);
    return {.min = middle - (reach * unit), .max = middle + (reach * unit)};
}

std::vector<Socket> CarPlaces(TrainPiece piece, std::uint32_t seats, std::uint32_t standing) {
    std::vector<Socket> places;
    for (const TrainDraw& draw : CarDraws(glm::vec3{0.0F}, {0.0F, 0.0F, 1.0F}, false, 0.0F, 0.0F, CarLamps::None,
                                          seats, standing, 1.0F)) {
        if (draw.piece == piece) {
            places.push_back({.offset = draw.transform.position,
                              .facesBack = std::abs(draw.transform.rotationDegrees.y) > 90.0F});
        }
    }
    return places;
}

}  // namespace mechapunk
