#pragma once

// REQ-302
// The civic centre: the square in the middle of every city, City Hall north of
// it, the intercity station south of it, and the strip of land the intercity
// track leaves the city by. The numbers here are the geometry the simulation
// lays and the view draws (specs/008-civic-centre/contracts/centre-geometry.md),
// not knobs: the ramps of the metro and the platforms fit these lengths only.
// Metres, x east, z south.

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

struct City;
struct CityNode;
struct EntityIdAllocator;
struct Building;
struct CityEdge;
struct Frontage;

// A rectangle of the land grid (Land.hpp), whole metres, half-open: it covers
// the cells x0 <= x < x1 and z0 <= z < z1.
struct LandRect {
    std::int32_t x0{}, z0{}, x1{}, z1{};
};

// From the middle of a street to the middle of the next: the square and the
// station's row; the columns west and east of the square; City Hall's row and
// the row beyond the station's, the longest because the metro climbs there.
inline constexpr std::int32_t kSquareBlockMeters = 134;
inline constexpr std::int32_t kSquareFlankMeters = 190;
inline constexpr std::int32_t kSquareRampMeters = 230;

inline constexpr std::uint32_t kSquareLotMeters = 110;
inline constexpr std::uint32_t kCityHallWidthMeters = 90;
inline constexpr std::uint32_t kCityHallDepthMeters = 60;
inline constexpr std::uint32_t kStationWidthMeters = 60;
inline constexpr std::uint32_t kStationDepthMeters = 110;
// More than two full trains of newcomers.
inline constexpr std::uint32_t kStationHallPlaces = 1000;
// How many the square has a seat or a place to stand for, and how far it is
// from its corner to such a place, about.
inline constexpr std::uint32_t kSquarePlaces = 120;
inline constexpr std::uint32_t kSquareWalkMeters = 70;
inline constexpr std::int32_t kStripWidthMeters = 16;
inline constexpr std::int32_t kStripLengthMeters = 4000;

// The fewest intersections a side with room for the square, a block either
// side of it and the station's.
inline constexpr std::uint32_t kLeastCentreGrid = 4;

// Saved with the city; none in a grid smaller than kLeastCentreGrid.
struct CityCentre {
    // The three buildings, invalid until their step of the plan raises them:
    // the land is kept free for them from the start.
    EntityId square;
    EntityId cityHall;
    EntityId station;
    // The crossings round the square: north-west, north-east, south-west and
    // south-east.
    std::array<NodeId, 4> corners{};
    // The corner where the metro stops: the south-west one.
    NodeId interchange;
    // The land under the intercity track, from behind the station southward.
    LandRect strip;
};

// The sides of the square a building can face it from.
enum class SquareSide : std::uint8_t { North, South, West, East };

// The column and the row of the square's north-west corner in a new grid of
// `gridSize` intersections a side; nothing when the grid is too small.
[[nodiscard]] std::optional<std::uint32_t> CentreBlock(std::uint32_t gridSize) noexcept;

// Puts the fixed lengths of the centre in place of the drawn ones; the gaps
// are those between neighbouring columns and rows, west and north first.
void FixCentreGaps(std::uint32_t block, std::vector<std::int32_t>& columnGaps,
                   std::vector<std::int32_t>& rowGaps);

// Whether the street from (row, column) east (`alongX`) or south is one no
// city may lack: the four round the square and those the metro dives along.
[[nodiscard]] bool CentreKeepsStreet(std::uint32_t block, std::uint32_t row,
                                     std::uint32_t column, bool alongX) noexcept;

// The centre of a city whose streets are laid on a grid of `gridSize`.
[[nodiscard]] CityCentre LayCentre(const City& city, std::uint32_t gridSize,
                                   std::uint32_t block);

// Raises City Hall north of the square, with a desk for every `deskArea` square
// metres of its offices. The city must have a centre and no City Hall yet.
// REQ-304
void RaiseCityHall(City& city, EntityIdAllocator& ids, std::uint32_t deskArea);

// Raises the central station south of the square, one hall for whoever comes by
// train, and lays the intercity line that ends in it. The city must have a
// centre and no station yet.
// REQ-308
void RaiseStation(City& city, EntityIdAllocator& ids);

// Raises the square itself: a lot without a building on it, with one room under
// the open sky that anybody may visit. The city must have a centre and no
// square yet.
// REQ-311
void RaiseSquare(City& city, EntityIdAllocator& ids);

// The buildings that are not civic: what a town has built for itself, by which
// it earns its metro (`metro.minBuildings`).
[[nodiscard]] std::size_t BuildingsButCivic(const City& city);

// The frontage of a lot of `width` metres in the middle of one side of the
// square, across the street from it. The city must have a centre.
[[nodiscard]] Frontage FrontageAtSquare(const City& city, SquareSide side,
                                        std::uint32_t width);

// The frontage of the square itself, on the station's street.
[[nodiscard]] Frontage SquareFrontage(const City& city);

// The land of the centre no other building may take: the strip, and the lots
// of the square, City Hall and the station while they are not built.
[[nodiscard]] std::vector<LandRect> CentreLand(const City& city);

// Whether no metro line may run along this street: the ends of City Hall's
// street, of the square's eastern one and of the one behind the station, where
// a line would meet the ramps.
[[nodiscard]] bool ClosedToMetro(const City& city, const CityEdge& edge);

// The metro dives under the centre: how high its track lies at a crossing, in
// millimetres above the street, for a line that runs east-west (`alongX`) or
// north-south there. Without a centre, and away from it, the two decks of
// `kLevelDeckMm`.
// REQ-314
[[nodiscard]] std::int32_t DeckAt(const City& city, const CityNode& node, bool alongX);

// Whether the metro passes this crossing without a station: it lies between
// two ramps, or too near the interchange.
// REQ-314
[[nodiscard]] bool NoStationAt(const City& city, NodeId node);

// Whether a line may stop at this crossing but never end there: the
// interchange, whose tail would lie on a ramp.
// REQ-314
[[nodiscard]] bool ServedOnlyInPassing(const City& city, NodeId node);

// The building a rider at the interchange leaves the metro by on the way to
// `goal` (or came in by from it): the station's hall for what lies south of its
// street, the square for the rest. Invalid at any other station.
// REQ-314
[[nodiscard]] EntityId CentreWayOut(const City& city, NodeId station, const Building& goal);

// How far beyond the grid the next ring of streets must stand for the metro to
// climb out south of the station, or nothing when any distance will do.
[[nodiscard]] std::optional<std::int32_t> RingGapForCentre(const City& city,
                                                           std::int32_t lastRowZ);

// The centre's own checks on load (ValidationCentre.cpp); they come before
// anything that reads the city's land.
[[nodiscard]] std::expected<void, std::string> ValidateCentre(const City& city);

}  // namespace mechapunk::sim
