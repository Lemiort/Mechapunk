#pragma once

// REQ-307
// The central station's hall as drawn: a vault of glass on steel arches over
// two tracks that end in it. Pure: in meters about the middle of its lot, x to
// the east and z to the south; the front looks north at the square and the
// trains come in from the south, so that the city and the viewer draw the same
// hall and tests read it without a graphics card.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "IntercityTrain.hpp"
#include "ObjectDraws.hpp"

namespace mechapunk {

// The models, in models/centre/.
enum class StationPiece : std::uint8_t {
    Ribs,
    Bars,
    Glass,
    Roof,
    Lights,
    Front,
    FrontGlass,
    Rear,
    RearGlass,
    Walls,
    WallGlass,
    Canopy,
    Sign,
    Line,
    Platforms,
    Edges,
    Deck,
    Stairs,
    Carpet,
    Rails,
    Board,
    BoardLines,
    Floor,
    Count
};
inline constexpr std::size_t kStationPieces = static_cast<std::size_t>(StationPiece::Count);
[[nodiscard]] const char* StationPieceName(StationPiece piece);

// The lot's size stands in Centre.hpp. The track's height, the two tracks' middles, and the floor of the platforms.
inline constexpr float kStationTrackMeters = 14.0F;
inline constexpr std::array<float, 2> kStationTracks{-5.0F, 5.0F};
inline constexpr float kStationPlatformMeters = 15.1F;
// The platforms run from the deck the stairs come up to, to the end of the lot.
inline constexpr float kStationPlatformFrom = -25.0F;
inline constexpr float kStationPlatformTo = 55.0F;
// Where the middle of a train at its platform is.
inline constexpr float kStationTrainZ = 16.0F;

// The top of the vault.
inline constexpr float kStationHeightMeters = 40.0F;

// REQ-310
// A seat of the train that stands at `platform` (0 east, 1 west).
[[nodiscard]] IntercitySeat SeatAtPlatform(std::uint32_t platform, std::uint32_t car, std::uint32_t place);
// The way of a newcomer from its seat in a train at `platform` (0 east, 1 west)
// to the hall's floor, and on from there through the doors to the pavement.
[[nodiscard]] std::vector<glm::vec3> AlightWay(std::uint32_t platform, std::uint32_t car, std::uint32_t place,
                                               std::uint32_t door);
[[nodiscard]] std::vector<glm::vec3> HallWay(std::uint32_t platform, std::uint32_t place);

// What closes the hall from above, and is left out to look inside.
[[nodiscard]] bool OfTheVault(const ObjectDraw& draw);
// The hall with its tracks; `open` without the vault, to look inside.
[[nodiscard]] std::vector<ObjectDraw> StationHallDraws(bool open);

}  // namespace mechapunk
