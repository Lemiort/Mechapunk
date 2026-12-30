// REQ-302
// The civic centre, checked on load: see Centre.hpp and the rules under
// "CityCentre" in specs/008-civic-centre/data-model.md.

#include <algorithm>
#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <utility>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Performance.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// The line as it was laid. Lengths may differ by a hair between machines: they
// are summed once, in floating point, when the track is laid.
// REQ-308
bool IsTheLineLaid(const IntercityLine& line, const IntercityLine& laid) {
    const auto same = [](const TrackSegment& a, const TrackSegment& b) {
        const std::uint32_t apart = a.lengthMm > b.lengthMm ? a.lengthMm - b.lengthMm : b.lengthMm - a.lengthMm;
        return a.from == b.from && a.to == b.to && a.control1 == b.control1 && a.control2 == b.control2 &&
               a.metersPerMinute == b.metersPerMinute && apart <= 2;
    };
    return line.platformMeters == laid.platformMeters && line.track.nodes == laid.track.nodes &&
           std::ranges::equal(line.track.segments, laid.track.segments, same) &&
           line.track.crossings == laid.track.crossings && line.track.platforms == laid.track.platforms;
}

}  // namespace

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
                    room.kind == RoomKind::Square || room.kind == RoomKind::Customs) == civic;
        });
        // REQ-323
        if (city.centre && building.id == city.centre->cityHall &&
            std::ranges::count(building.rooms, RoomKind::Customs, &Room::kind) != 1) {
            return fail("City Hall has no customs, or more than one");
        }
        const bool dressed = building.style == BuildingStyle::CityHall ||
                             building.style == BuildingStyle::CentralStation ||
                             building.style == BuildingStyle::Square;
        if (civic != named || civic != dressed || !rooms) {
            return fail(std::format("Building '{}' is not a civic building of the centre", building.name));
        }
    }
    if (!city.centre) {
        if (city.intercity) {
            return fail("An intercity line without a station");
        }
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
    // REQ-311
    const auto place = std::ranges::find(city.buildings, centre.square, &Building::id);
    if (place == city.buildings.end() || place->style != BuildingStyle::Square ||
        place->lotWidth != kSquareLotMeters || place->lotDepth != kSquareLotMeters ||
        place->frontage != SquareFrontage(city) || place->rooms.size() != 1 ||
        place->rooms.front().kind != RoomKind::Square || place->rooms.front().capacity != kSquarePlaces) {
        return fail("The square is not the open lot in the middle");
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
    // REQ-308
    const auto station = std::ranges::find(city.buildings, centre.station, &Building::id);
    if (station == city.buildings.end() || station->style != BuildingStyle::CentralStation ||
        station->lotWidth != kStationWidthMeters || station->lotDepth != kStationDepthMeters ||
        station->frontage != FrontageAtSquare(city, SquareSide::South, kStationWidthMeters) ||
        station->rooms.size() != 1 || station->rooms.front().kind != RoomKind::StationHall) {
        return fail("The central station does not stand south of the square");
    }
    if (!city.intercity || !IsTheLineLaid(*city.intercity, LayIntercity(city))) {
        return fail("The intercity line does not run from the station along its strip");
    }
    return {};
}

// REQ-312
std::expected<void, std::string> ValidatePerformance(const WorldState& state) {
    if (!state.performance) {
        return {};
    }
    const Performance& music = *state.performance;
    const auto performer = std::ranges::find(state.robots, music.performer, &Robot::id);
    const Building* square = state.city.centre ? state.city.FindBuilding(state.city.centre->square) : nullptr;
    if (square == nullptr || performer == state.robots.end() || performer->activity != RobotActivity::Visiting ||
        performer->location != square->rooms.front().id) {
        return std::unexpected("Music on the square by nobody who is there");
    }
    if (music.startedAt > state.tick || music.endsAt <= state.tick || music.tips < 0 || state.weather.rain > 0) {
        return std::unexpected("Music on the square at the wrong time");
    }
    return {};
}

}  // namespace mechapunk::sim
