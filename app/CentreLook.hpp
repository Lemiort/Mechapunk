#pragma once

// REQ-303
// How the central square looks: paving, planted beds, trees, benches, lamps
// and the monument; and the clock on City Hall's tower. Pure: everything is in meters about the middle of the
// square, x to the east and z to the south, so that the city and the viewer
// draw the same square and tests read it without a graphics card.

#include <cstddef>
#include <cstdint>
#include <array>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "ObjectDraws.hpp"
#include "Props.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// The building whose outside goes when `chosen` is opened: none for the
// square, which has no inside and stays as it is.
[[nodiscard]] sim::EntityId OpenedUp(const sim::City& city, sim::EntityId chosen);

// The centre's models, in models/centre/.
enum class CentrePiece : std::uint8_t { MonumentPlinth, MonumentFigure, ClockFace, ClockRim, Emblem, Count };
inline constexpr std::size_t kCentrePieces = static_cast<std::size_t>(CentrePiece::Count);
[[nodiscard]] const char* CentrePieceName(CentrePiece piece);

// A box that stands on the ground: a stretch of paving, a bed's rim or its earth.
struct SquareSlab {
    glm::vec3 middle{0.0F};
    glm::vec3 size{1.0F};
    glm::vec3 color{1.0F};
    Pattern pattern{Pattern::None};
};
struct SquareShape {
    std::vector<SquareSlab> slabs;
    std::vector<ParkProp> props;  // Trees, benches and lamps.
};
[[nodiscard]] const SquareShape& ShapeOfSquare();

// Where a performer plays, south of the monument, and how much paving round
// it stays free for the ones who listen.
inline constexpr glm::vec3 kPerformerSpot{0.0F, 0.0F, 30.0F};
inline constexpr float kPerformerRoomMeters = 8.0F;
// The corner beside the metro's stop is kept free for its way up: west of x
// and south of z.
inline constexpr float kMetroExitX = -33.0F;
inline constexpr float kMetroExitZ = 37.0F;

// A place to sit on a bench, and the way the robot on it looks.
struct SquareSeat {
    glm::vec3 position{0.0F};  // On the paving, under the seat.
    float yawDegrees{};        // 0 looks south.
};
// Two on every bench, in the benches' order.
[[nodiscard]] const std::vector<SquareSeat>& SquareSeats();

// The floodlights on the paving round the monument, at night: warm on its face and
// cold from behind, so its outline stands out.
// REQ-313
struct FloodLamp {
    glm::vec3 lens{0.0F};
    glm::vec3 color{1.0F};
};
inline constexpr std::array<FloodLamp, 4> kMonumentFloods{{{{-6.5F, 0.5F, 6.5F}, {1.5F, 1.0F, 0.5F}},
                                                           {{6.5F, 0.5F, 6.5F}, {1.5F, 1.0F, 0.5F}},
                                                           {{-6.5F, 0.5F, -6.5F}, {0.2F, 1.2F, 1.6F}},
                                                           {{6.5F, 0.5F, -6.5F}, {0.2F, 1.2F, 1.6F}}}};
// What they shine on, and half the angle of their light.
inline constexpr glm::vec3 kMonumentAim{0.0F, 12.0F, 0.0F};
inline constexpr float kFloodCutoff = 25.0F;
// Their boxes, each with a glowing lens on top.
[[nodiscard]] std::vector<ObjectDraw> FloodDraws();

// The monument in the middle of the square.
[[nodiscard]] std::vector<ObjectDraw> MonumentDraws();
// The whole square.
[[nodiscard]] std::vector<ObjectDraw> SquareDraws();

// REQ-306
// The clock: a face on the head between the towers, before and behind, and on
// the outer side of each tower, in meters about the middle of City Hall's lot. Its
// height and reach stand in KitPlan.hpp.
// How far from the middle of the lot the wall is that looks along `out`.
[[nodiscard]] float ClockWallMeters(glm::vec3 out);
// How far a face with its hands stands out from the wall.
inline constexpr float kClockDepthMeters = 0.9F;

// How far the hands have turned from 12, clockwise as one reads them.
struct ClockHands {
    float hourDegrees{};
    float minuteDegrees{};
};
[[nodiscard]] ClockHands HandsAt(double minuteOfDay);
// The four faces with their rims, which never move.
[[nodiscard]] std::vector<ObjectDraw> ClockFaceDraws();
// The city's emblem, on the blank wall over City Hall's doors.
[[nodiscard]] ObjectDraw EmblemDraw();
// The hour and the minute hand of each face, in the faces' order.
[[nodiscard]] std::vector<ObjectDraw> ClockHandDraws(double minuteOfDay);

}  // namespace mechapunk
