// REQ-302
// The civic centre on the land: see Centre.hpp.

#include "mechapunk/sim/Centre.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim {

std::optional<std::uint32_t> CentreBlock(std::uint32_t gridSize) noexcept {
    if (gridSize < kLeastCentreGrid) {
        return std::nullopt;
    }
    // The middle of the blocks, the lower one of an even number of them.
    return (gridSize - 2) / 2;
}

void FixCentreGaps(std::uint32_t block, std::vector<std::int32_t>& columnGaps,
                   std::vector<std::int32_t>& rowGaps) {
    const auto fix = [](std::vector<std::int32_t>& gaps, std::size_t index, std::int32_t meters) {
        if (index < gaps.size()) {
            gaps[index] = meters;
        }
    };
    fix(columnGaps, block - 1, kSquareFlankMeters);
    fix(columnGaps, block, kSquareBlockMeters);
    fix(columnGaps, block + 1, kSquareFlankMeters);
    fix(rowGaps, block - 1, kSquareRampMeters);
    fix(rowGaps, block, kSquareBlockMeters);
    fix(rowGaps, block + 1, kSquareBlockMeters);
    fix(rowGaps, block + 2, kSquareRampMeters);
}

bool CentreKeepsStreet(std::uint32_t block, std::uint32_t row, std::uint32_t column,
                       bool alongX) noexcept {
    if (alongX) {
        const bool cityHalls = row == block && column == block;
        const bool stations = row == block + 1 && column + 1 >= block && column <= block + 1;
        return cityHalls || stations;
    }
    const bool east = column == block + 1 && row == block;
    const bool west = column == block && row + 1 >= block && row <= block + 2;
    return east || west;
}

CityCentre LayCentre(const City& city, std::uint32_t gridSize, std::uint32_t block) {
    const std::uint32_t northWest = (block * gridSize) + block;
    CityCentre centre;
    centre.corners = {NodeId{northWest}, NodeId{northWest + 1}, NodeId{northWest + gridSize},
                      NodeId{northWest + gridSize + 1}};
    centre.interchange = centre.corners[2];
    // The strip starts in the street behind the station, which no lot takes.
    const CityNode& corner = city.nodes[centre.interchange.value];
    const std::int32_t middle = corner.x + (kSquareBlockMeters / 2);
    const std::int32_t start = corner.z + kSquareBlockMeters;
    centre.strip = {.x0 = middle - (kStripWidthMeters / 2),
                    .z0 = start,
                    .x1 = middle + (kStripWidthMeters / 2),
                    .z1 = start + kStripLengthMeters};
    return centre;
}

namespace {

// A frontage in the middle of a street between two corners of the square.
Frontage InTheMiddle(NodeId from, NodeId to, std::int32_t side, std::uint32_t width) {
    const std::uint32_t plot = width + (2 * static_cast<std::uint32_t>(kLotMarginMeters));
    const auto street = static_cast<std::uint32_t>(kSquareBlockMeters);
    return {.from = from, .to = to, .side = side, .offset = plot < street ? (street - plot) / 2 : 0};
}

}  // namespace

Frontage FrontageAtSquare(const City& city, SquareSide side, std::uint32_t width) {
    // Streets are stored from west to east and from north to south; the right
    // of the first is south, of the second west (Land.hpp, decision 4).
    const auto& corners = city.centre.value().corners;
    switch (side) {
        case SquareSide::North: return InTheMiddle(corners[0], corners[1], -1, width);
        case SquareSide::South: return InTheMiddle(corners[2], corners[3], 1, width);
        case SquareSide::West: return InTheMiddle(corners[0], corners[2], 1, width);
        case SquareSide::East: break;
    }
    return InTheMiddle(corners[1], corners[3], -1, width);
}

Frontage SquareFrontage(const City& city) {
    const auto& corners = city.centre.value().corners;
    return InTheMiddle(corners[2], corners[3], -1, kSquareLotMeters);
}

// REQ-304
void RaiseCityHall(City& city, EntityIdAllocator& ids, std::uint32_t deskArea) {
    Building hall{.id = ids.Allocate(),
                  .name = "City Hall",
                  .kind = BuildingKind::Civic,
                  .style = BuildingStyle::CityHall,
                  .shift = {},
                  .rooms = {}};
    hall.floors = RulesOf(PlanStyleOf(hall)).minFloors;
    hall.lotWidth = kCityHallWidthMeters;
    hall.lotDepth = kCityHallDepthMeters;
    hall.frontage = FrontageAtSquare(city, SquareSide::North, hall.lotWidth);
    hall.entrance = EntranceOf(city, hall.frontage, hall.lotWidth);
    // A room for every open office; and for the counters by the entrance;
    // the halls, the mayor's office and the works of the clock are nobody's place of work.
    for (const LabFloorPlan& plan : PlanInterior(WorkplacePlanParams(hall)).floors) {
        std::uint32_t named = 0;
        for (const std::size_t zone : WorkspaceZonesOfFloor(plan)) {
            const bool counters = plan.units[zone].kind == LabSpace::Counters;
            const std::uint32_t places = WorkspaceCapacity(plan.units[zone], deskArea);
            // The counters of one side are customs; its clerks are the first.
            // REQ-323
            const bool customs = counters && !std::ranges::contains(hall.rooms, RoomKind::Customs, &Room::kind);
            ++named;
            hall.rooms.push_back({.id = ids.Allocate(),
                                  .name = customs ? "Customs" : std::format("City {} {}-{:02}", counters ? "Counters" : "Office", plan.floor, named),
                                  .kind = customs ? RoomKind::Customs : RoomKind::CivicOffice,
                                  .floor = plan.floor,
                                  .capacity = counters ? std::min(places, kCityHallCounters) : places,
                                  .unit = static_cast<std::uint32_t>(zone)});
        }
    }
    city.centre.value().cityHall = hall.id;
    city.buildings.push_back(std::move(hall));
}

// REQ-308
void RaiseStation(City& city, EntityIdAllocator& ids) {
    Building station{.id = ids.Allocate(),
                     .name = "Central Station",
                     .kind = BuildingKind::Civic,
                     .style = BuildingStyle::CentralStation,
                     .shift = {},
                     .rooms = {}};
    station.floors = 1;
    station.lotWidth = kStationWidthMeters;
    station.lotDepth = kStationDepthMeters;
    station.frontage = FrontageAtSquare(city, SquareSide::South, station.lotWidth);
    station.entrance = EntranceOf(city, station.frontage, station.lotWidth);
    station.rooms.push_back({.id = ids.Allocate(),
                             .name = "Station Hall",
                             .kind = RoomKind::StationHall,
                             .capacity = kStationHallPlaces});
    city.centre.value().station = station.id;
    city.buildings.push_back(std::move(station));
    city.intercity = LayIntercity(city);
}

// REQ-311
void RaiseSquare(City& city, EntityIdAllocator& ids) {
    Building square{.id = ids.Allocate(),
                    .name = "Central Square",
                    .kind = BuildingKind::Civic,
                    .style = BuildingStyle::Square,
                    .shift = {},
                    .rooms = {}};
    square.floors = 1;
    square.lotWidth = kSquareLotMeters;
    square.lotDepth = kSquareLotMeters;
    square.frontage = SquareFrontage(city);
    square.entrance = EntranceOf(city, square.frontage, square.lotWidth);
    square.rooms.push_back({.id = ids.Allocate(),
                            .name = "Central Square",
                            .kind = RoomKind::Square,
                            .capacity = kSquarePlaces});
    city.centre.value().square = square.id;
    city.buildings.push_back(std::move(square));
}

std::size_t BuildingsButCivic(const City& city) {
    return static_cast<std::size_t>(std::ranges::count_if(
        city.buildings, [](const Building& building) { return building.kind != BuildingKind::Civic; }));
}

std::vector<LandRect> CentreLand(const City& city) {
    std::vector<LandRect> land;
    if (!city.centre) {
        return land;
    }
    const CityCentre& centre = *city.centre;
    land.push_back(centre.strip);
    if (!centre.square.IsValid()) {
        land.push_back(LotRect(city, SquareFrontage(city), kSquareLotMeters, kSquareLotMeters));
    }
    if (!centre.cityHall.IsValid()) {
        land.push_back(LotRect(city, FrontageAtSquare(city, SquareSide::North, kCityHallWidthMeters),
                               kCityHallWidthMeters, kCityHallDepthMeters));
    }
    if (!centre.station.IsValid()) {
        land.push_back(LotRect(city, FrontageAtSquare(city, SquareSide::South, kStationWidthMeters),
                               kStationWidthMeters, kStationDepthMeters));
    }
    return land;
}

namespace {

// The crossing behind the station, one block south of the interchange.
bool BehindStation(const City& city, const CityNode& node) {
    const CityNode& interchange = city.nodes[city.centre->interchange.value];
    return node.x == interchange.x && node.z == interchange.z + kSquareBlockMeters;
}

}  // namespace

bool ClosedToMetro(const City& city, const CityEdge& edge) {
    if (!city.centre) {
        return false;
    }
    const auto& corners = city.centre->corners;
    const auto touches = [&](NodeId corner) { return edge.from == corner || edge.to == corner; };
    const bool alongX = city.nodes[edge.from.value].z == city.nodes[edge.to.value].z;
    if (alongX && (BehindStation(city, city.nodes[edge.from.value]) ||
                   BehindStation(city, city.nodes[edge.to.value]))) {
        return true;
    }
    return alongX ? touches(corners[0]) : touches(corners[3]);
}

// REQ-314
bool ServedOnlyInPassing(const City& city, NodeId node) {
    return city.centre && node == city.centre->interchange;
}

// REQ-314
EntityId CentreWayOut(const City& city, NodeId station, const Building& goal) {
    if (!city.centre || station != city.centre->interchange) {
        return {};
    }
    const CityCentre& centre = *city.centre;
    if (goal.id == centre.station || goal.id == centre.square) {
        return goal.id;
    }
    const bool south = city.nodes[goal.entrance.value].z > city.nodes[station.value].z;
    return south ? centre.station : centre.square;
}

// REQ-314
std::int32_t DeckAt(const City& city, const CityNode& node, bool alongX) {
    constexpr std::int32_t kInterchangeRowMm = -8000;
    constexpr std::int32_t kInterchangeColumnMm = -14000;
    constexpr std::int32_t kBetweenRampsMm = -6000;
    if (city.centre) {
        const auto& corners = city.centre->corners;
        if (node.id == city.centre->interchange) {
            return alongX ? kInterchangeRowMm : kInterchangeColumnMm;
        }
        if (alongX && node.id == corners[3]) {
            return kInterchangeRowMm;
        }
        if (!alongX && (node.id == corners[0] || BehindStation(city, node))) {
            return kBetweenRampsMm;
        }
    }
    return kLevelDeckMm[alongX ? 0 : 1];
}

// REQ-314
bool NoStationAt(const City& city, NodeId node) {
    return city.centre && (node == city.centre->corners[0] || node == city.centre->corners[3] ||
                           BehindStation(city, city.nodes[node.value]));
}

std::optional<std::int32_t> RingGapForCentre(const City& city, std::int32_t lastRowZ) {
    if (!city.centre) {
        return std::nullopt;
    }
    const std::int32_t behindStation =
        city.nodes[city.centre->interchange.value].z + kSquareBlockMeters;
    return lastRowZ == behindStation ? std::optional{kSquareRampMeters} : std::nullopt;
}

}  // namespace mechapunk::sim
