// REQ-302
// The civic centre, checked on load: see Centre.hpp and the rules under
// "CityCentre" in specs/008-civic-centre/data-model.md.

#include <algorithm>
#include <expected>
#include <format>
#include <string>
#include <utility>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk::sim {

std::expected<void, std::string> ValidateCentre(const City& city) {
    const auto fail = [](std::string message) { return std::unexpected(std::move(message)); };
    // Civic rooms and civic buildings go together, and the centre names each.
    // REQ-304
    for (const Building& building : city.buildings) {
        const bool civic = building.kind == BuildingKind::Civic;
        const bool named = city.centre && (building.id == city.centre->cityHall ||
                                           building.id == city.centre->station ||
                                           building.id == city.centre->square);
        const bool rooms = std::ranges::all_of(building.rooms, [&](const Room& room) {
            return (room.kind == RoomKind::CivicOffice || room.kind == RoomKind::StationHall ||
                    room.kind == RoomKind::Square) == civic;
        });
        const bool dressed = building.style == BuildingStyle::CityHall ||
                             building.style == BuildingStyle::CentralStation ||
                             building.style == BuildingStyle::Square;
        if (civic != named || civic != dressed || !rooms) {
            return fail(std::format("Building '{}' is not a civic building of the centre", building.name));
        }
    }
    if (!city.centre) {
        return {};
    }
    const CityCentre& centre = *city.centre;
    if (std::ranges::any_of(centre.corners,
                            [&](NodeId corner) { return corner.value >= city.nodes.size(); })) {
        return fail("The square has a corner the city does not have");
    }
    const auto at = [&](std::size_t corner) -> const CityNode& {
        return city.nodes[centre.corners[corner].value];
    };
    // The streets are stored from west to east and from north to south, which
    // the frontages at the square rely on.
    const auto joined = [&](std::size_t from, std::size_t to) {
        return std::ranges::any_of(city.edges, [&](const CityEdge& edge) {
            return edge.from == centre.corners[from] && edge.to == centre.corners[to];
        });
    };
    const bool square = at(1).x - at(0).x == kSquareBlockMeters && at(1).z == at(0).z &&
                        at(2).x == at(0).x && at(2).z - at(0).z == kSquareBlockMeters &&
                        at(3).x == at(1).x && at(3).z == at(2).z;
    if (!square || !joined(0, 1) || !joined(2, 3) || !joined(0, 2) || !joined(1, 3)) {
        return fail("The square is no block with a street on each side");
    }
    if (centre.interchange != centre.corners[2]) {
        return fail("The metro's stop at the square is not at its south-west corner");
    }
    // The lot of a building that stands is no longer kept free, so an id that
    // names nothing would give its land away. The square and the station are
    // not built yet.
    if (centre.square.IsValid() || centre.station.IsValid()) {
        return fail("The centre names a building the city does not have");
    }
    // REQ-304
    const auto hall = std::ranges::find(city.buildings, centre.cityHall, &Building::id);
    if (hall == city.buildings.end() || hall->style != BuildingStyle::CityHall ||
        hall->lotWidth != kCityHallWidthMeters ||
        hall->frontage != FrontageAtSquare(city, SquareSide::North, kCityHallWidthMeters)) {
        return fail("City Hall does not stand north of the square");
    }
    const std::int32_t middle = at(2).x + (kSquareBlockMeters / 2);
    const LandRect& strip = centre.strip;
    if (strip.x0 != middle - (kStripWidthMeters / 2) || strip.x1 != middle + (kStripWidthMeters / 2) ||
        strip.z0 != at(2).z + kSquareBlockMeters || strip.z1 != strip.z0 + kStripLengthMeters) {
        return fail("The strip of the intercity track does not lie behind the station");
    }
    return {};
}

}  // namespace mechapunk::sim
