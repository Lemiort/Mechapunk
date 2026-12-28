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

// What closes the hall from above, and is left out to look inside.
[[nodiscard]] bool OfTheVault(const ObjectDraw& draw);
// The hall with its tracks; `open` without the vault, to look inside.
[[nodiscard]] std::vector<ObjectDraw> StationHallDraws(bool open);

}  // namespace mechapunk
