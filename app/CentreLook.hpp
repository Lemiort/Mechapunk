#pragma once

// REQ-303
// How the central square looks: paving, planted beds, trees, benches, lamps
// and the monument. Pure: everything is in meters about the middle of the
// square, x to the east and z to the south, so that the city and the viewer
// draw the same square and tests read it without a graphics card.

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "ObjectDraws.hpp"
#include "Props.hpp"

namespace mechapunk {

// The centre's models, in models/centre/.
enum class CentrePiece : std::uint8_t { MonumentPlinth, MonumentFigure, Count };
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

// The monument in the middle of the square.
[[nodiscard]] std::vector<ObjectDraw> MonumentDraws();
// The whole square.
[[nodiscard]] std::vector<ObjectDraw> SquareDraws();

}  // namespace mechapunk
