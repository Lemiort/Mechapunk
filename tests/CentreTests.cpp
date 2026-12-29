// The civic centre on the land: the square in the middle of the grid, the lots
// and the strip kept free for it, and the streets round it.
// REQ-302

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/NetworkPlan.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::City Generate(std::uint64_t seed, bool town, std::uint32_t residents, std::uint32_t grid = 0) {
    sim::CityParams params{.gridSize = grid, .residents = residents};
    params.city.seedTown = town ? 1 : 0;
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity(params, random, ids);
}

const sim::CityNode& Corner(const sim::City& city, std::size_t corner) {
    return city.nodes[city.centre->corners[corner].value];
}

bool HasStreet(const sim::City& city, std::int32_t x0, std::int32_t z0, std::int32_t x1, std::int32_t z1) {
    return std::ranges::any_of(city.edges, [&](const sim::CityEdge& edge) {
        const sim::CityNode& a = city.nodes[edge.from.value];
        const sim::CityNode& b = city.nodes[edge.to.value];
        // A ring stores the streets that join it to the grid from its own end.
        return (a.x == x0 && a.z == z0 && b.x == x1 && b.z == z1) ||
               (a.x == x1 && a.z == z1 && b.x == x0 && b.z == z0);
    });
}

// How many columns (or rows) of streets stand west and east of the square.
std::pair<std::size_t, std::size_t> Beside(const sim::City& city, bool columns) {
    std::set<std::int32_t> lines;
    for (const sim::CityNode& node : city.nodes) {
        lines.insert(columns ? node.x : node.z);
    }
    const std::int32_t low = columns ? Corner(city, 0).x : Corner(city, 0).z;
    const std::int32_t high = columns ? Corner(city, 3).x : Corner(city, 3).z;
    return {std::distance(lines.begin(), lines.find(low)), std::distance(lines.find(high), lines.end()) - 1};
}

}  // namespace

TEST(Centre, TheSquareIsTheMiddleBlockOfTownsAndCities) {
    for (const std::uint64_t seed : {1U, 2U, 3U}) {
        for (const bool town : {true, false}) {
            const sim::City city = Generate(seed, town, town ? 30 : 1500);
            ASSERT_TRUE(city.centre.has_value()) << "seed " << seed;
            EXPECT_TRUE(sim::ValidateCentre(city)) << sim::ValidateCentre(city).error();
            for (const bool columns : {true, false}) {
                const auto [before, after] = Beside(city, columns);
                EXPECT_TRUE(before == after || before + 1 == after) << before << " and " << after;
            }
        }
    }
}

// The lengths of contracts/centre-geometry.md; the draws may leave out none of
// these streets, however many they leave out elsewhere.
TEST(Centre, TheBlocksRoundTheSquareHaveTheirLengthsAndStreets) {
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        sim::CityParams params{.gridSize = 8, .residents = 100};
        params.city.streetRemovalOdds = 1;  // Leaves out every street it may.
        sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
        sim::EntityIdAllocator ids;
        const sim::City city = sim::GenerateCity(params, random, ids);
        ASSERT_TRUE(city.centre.has_value());
        const std::int32_t x = Corner(city, 0).x;
        const std::int32_t z = Corner(city, 0).z;
        EXPECT_TRUE(HasStreet(city, x, z, x + 134, z));
        EXPECT_TRUE(HasStreet(city, x + 134, z, x + 134, z + 134));
        EXPECT_TRUE(HasStreet(city, x - 190, z + 134, x, z + 134));
        EXPECT_TRUE(HasStreet(city, x, z + 134, x + 134, z + 134));
        EXPECT_TRUE(HasStreet(city, x + 134, z + 134, x + 134 + 190, z + 134));
        EXPECT_TRUE(HasStreet(city, x, z - 230, x, z));
        EXPECT_TRUE(HasStreet(city, x, z, x, z + 134));
        EXPECT_TRUE(HasStreet(city, x, z + 134, x, z + 268));
        EXPECT_TRUE(HasStreet(city, x, z + 268, x, z + 268 + 230));
    }
}

TEST(Centre, TheDormitoryAndTheWorkshopFaceTheSquare) {
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        const sim::City city = Generate(seed, true, 30);
        // City Hall, the station and the square are the first buildings of all.
        const sim::Building& dormitory = city.buildings.at(3);
        const sim::Building& workshop = city.buildings.at(4);
        EXPECT_EQ(dormitory.frontage,
                  sim::FrontageAtSquare(city, sim::SquareSide::West, dormitory.lotWidth));
        EXPECT_EQ(workshop.frontage,
                  sim::FrontageAtSquare(city, sim::SquareSide::East, workshop.lotWidth));
        // Facing east and west: each looks at the square between them.
        EXPECT_EQ(sim::FacingOf(city, dormitory.frontage), 1);
        EXPECT_EQ(sim::FacingOf(city, workshop.frontage), 3);
        EXPECT_NE(dormitory.entrance, workshop.entrance);
    }
}

// FR-006
TEST(Centre, TheSameSeedGivesTheSameCentre) {
    for (const bool town : {true, false}) {
        const sim::City one = Generate(4, town, town ? 30 : 1500);
        const sim::City two = Generate(4, town, town ? 30 : 1500);
        ASSERT_TRUE(one.centre && two.centre);
        EXPECT_EQ(one.centre->corners, two.centre->corners);
        EXPECT_EQ(one.centre->interchange, two.centre->interchange);
        EXPECT_EQ(one.nodes.size(), two.nodes.size());
        for (std::size_t corner = 0; corner < 4; ++corner) {
            EXPECT_EQ(Corner(one, corner).x, Corner(two, corner).x);
            EXPECT_EQ(Corner(one, corner).z, Corner(two, corner).z);
        }
    }
}

TEST(Centre, NothingFitsOnTheLandOfTheCentre) {
    const sim::City city = Generate(1, true, 30);
    std::vector<sim::LandRect> kept = sim::CentreLand(city);
    // City Hall, the station and the square stand, so their lots are taken as
    // any building's is; the strip of the tracks is left.
    ASSERT_EQ(kept.size(), 1U);
    const sim::Building& hall = city.buildings.at(0);
    ASSERT_EQ(hall.id, city.centre->cityHall);
    kept.push_back(sim::LotRect(city, hall.frontage, hall.lotWidth, hall.lotDepth));
    const sim::Building& station = city.buildings.at(1);
    ASSERT_EQ(station.id, city.centre->station);
    kept.push_back(sim::LotRect(city, station.frontage, station.lotWidth, station.lotDepth));
    const sim::Building& square = city.buildings.at(2);
    ASSERT_EQ(square.id, city.centre->square);
    kept.push_back(sim::LotRect(city, square.frontage, square.lotWidth, square.lotDepth));
    // Every map of the land keeps it, also one made without `LandOf`.
    const sim::LandMap land(city);
    EXPECT_TRUE(land.Fits(kept.back()));
    for (const sim::LandRect& rect : sim::CentreLand(city)) {
        EXPECT_FALSE(land.Fits({rect.x0 + 4, rect.z0 + 30, rect.x0 + 12, rect.z0 + 40}));
        EXPECT_FALSE(land.Fits({rect.x0 + 4, rect.z1 - 20, rect.x0 + 12, rect.z1 - 10}));
    }
    // City Hall stands north of the square and the station south of it, each
    // looking at it, and both lots lie clear of the streets.
    const auto facing = [&](sim::SquareSide side, std::uint32_t width) {
        return sim::FacingOf(city, sim::FrontageAtSquare(city, side, width));
    };
    EXPECT_EQ(facing(sim::SquareSide::North, sim::kCityHallWidthMeters), 0);
    EXPECT_EQ(facing(sim::SquareSide::South, sim::kStationWidthMeters), 2);
    sim::City without = city;
    without.centre.reset();
    const sim::LandMap streets(without);
    for (std::size_t lot = 1; lot < kept.size(); ++lot) {
        EXPECT_TRUE(streets.Fits(kept[lot])) << lot;
    }
}

// REQ-302: a town that grows keeps the square in its middle, its land free and
// a first ring wide enough for the metro's climb.
TEST(Centre, AGrowingTownKeepsItsCentre) {
    sim::SimSettings settings = sim::TownSettings();
    settings.city.freePlotsMin = 12;  // A ring soon, not only when land is scarce.
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = settings});
    const std::size_t atFirst = world.State().city.nodes.size();
    world.RunFor(60 * sim::kMinutesPerDay);
    const sim::City& city = world.State().city;
    ASSERT_GT(city.nodes.size(), atFirst) << "the town laid no ring";
    ASSERT_TRUE(sim::ValidateWorldState(world.State()));
    for (const bool columns : {true, false}) {
        const auto [before, after] = Beside(city, columns);
        EXPECT_EQ(before, after);
    }
    EXPECT_TRUE(HasStreet(city, Corner(city, 2).x, Corner(city, 2).z + 134, Corner(city, 2).x,
                          Corner(city, 2).z + 134 + 230));
    for (const sim::Building& building : city.buildings) {
        const sim::LandRect lot =
            sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
        for (const sim::LandRect& kept : sim::CentreLand(city)) {
            EXPECT_FALSE(sim::Overlaps(lot, kept)) << building.name;
        }
    }
}

TEST(Centre, TheMetroPassesTheSquareSouthAndWest) {
    const sim::City city = Generate(2, false, 1500);
    ASSERT_TRUE(city.centre.has_value());
    EXPECT_TRUE(std::ranges::any_of(city.stations, [&](const sim::Station& station) {
        return station.node == city.centre->interchange;
    }));
    for (const sim::Station& station : city.stations) {
        EXPECT_NE(city.nodes[station.node.value].z, Corner(city, 0).z);
        EXPECT_NE(city.nodes[station.node.value].x, Corner(city, 3).x);
    }
    // The two streets along City Hall's row that meet the north-west corner,
    // the two along the eastern column that meet the south-east one, and those
    // behind the station.
    std::set<std::pair<std::uint32_t, std::uint32_t>> closed;
    for (const sim::CityEdge& edge : city.edges) {
        if (sim::ClosedToMetro(city, edge)) {
            closed.insert({edge.from.value, edge.to.value});
        }
    }
    const std::uint32_t nw = city.centre->corners[0].value;
    const std::uint32_t se = city.centre->corners[3].value;
    std::uint32_t size = 0;
    while (size * size < city.nodes.size()) {
        ++size;
    }
    const std::set<std::pair<std::uint32_t, std::uint32_t>> expected{
        {nw - 1, nw}, {nw, nw + 1}, {se - size, se}, {se, se + size},
        {nw + (2 * size) - 1, nw + (2 * size)}, {nw + (2 * size), nw + (2 * size) + 1}};
    for (const auto& street : closed) {
        EXPECT_TRUE(expected.contains(street)) << street.first << " to " << street.second;
    }
    EXPECT_TRUE(closed.contains({nw, nw + 1}));
    EXPECT_TRUE(closed.contains({se - size, se}));
}

// Every robot rides along City Hall's street, or down the eastern one: the
// planner still lays no track there, its tails included.
TEST(Centre, ThePlannerKeepsOffTheClosedStreets) {
    sim::CityParams params{.gridSize = 7, .residents = 300};
    params.city.plannedMetro = 1;
    params.city.streetRemovalOdds = 1000;
    sim::Pcg32 random = sim::Pcg32::FromSeed(3);
    sim::EntityIdAllocator ids;
    const sim::City city = sim::GenerateCity(params, random, ids);
    ASSERT_TRUE(city.centre.has_value());
    const std::uint32_t size = 7;
    const std::uint32_t row = city.centre->corners[0].value / size;
    const std::uint32_t column = city.centre->corners[3].value % size;
    for (const bool alongRow : {true, false}) {
        const auto node = [&](std::uint32_t step) {
            return sim::NodeId{alongRow ? (row * size) + step : (step * size) + column};
        };
        std::vector<sim::Commute> commutes;
        for (std::uint32_t from = 0; from < size; ++from) {
            for (std::uint32_t to = 0; to < size; ++to) {
                if (from != to) {
                    commutes.push_back({.home = node(from), .work = node(to), .robots = 500});
                }
            }
        }
        const auto step = sim::PlanNetwork(city, commutes, sim::MetroSettings{});
        if (!step) {
            continue;  // Nothing worth its cost off the closed streets.
        }
        for (std::size_t at = 1; at < step->path.size(); ++at) {
            for (const sim::CityEdge& edge : city.edges) {
                const bool here = (edge.from == step->path[at - 1] && edge.to == step->path[at]) ||
                                  (edge.to == step->path[at - 1] && edge.from == step->path[at]);
                EXPECT_FALSE(here && sim::ClosedToMetro(city, edge)) << at;
            }
        }
    }
    // A tail may not reach into City Hall's street from the east, nor a path
    // that joins a station take it: it goes round.
    const std::uint32_t nw = city.centre->corners[0].value;
    EXPECT_FALSE(sim::TailFits(city, sim::NodeId{nw + 1}, sim::NodeId{nw + 2}));
    const std::vector<sim::NodeId> round = sim::PlanTrackPath(
        city, sim::NodeId{nw + 1}, sim::NodeId{UINT32_MAX}, sim::NodeId{nw}, true);
    ASSERT_GE(round.size(), 2U);
    EXPECT_NE(round[1], sim::NodeId{nw});
}

// REQ-304: City Hall stands north of the square from the first day, in towns and
// in cities, with offices on its floors.
TEST(Centre, CityHallStandsNorthOfTheSquareFromDayOne) {
    for (const bool town : {true, false}) {
        const sim::City city = Generate(5, town, town ? 30 : 1500);
        ASSERT_TRUE(city.centre.has_value());
        const sim::Building* hall = city.FindBuilding(city.centre->cityHall);
        ASSERT_NE(hall, nullptr);
        EXPECT_EQ(hall->kind, sim::BuildingKind::Civic);
        EXPECT_EQ(hall->style, sim::BuildingStyle::CityHall);
        EXPECT_EQ(hall->frontage, sim::FrontageAtSquare(city, sim::SquareSide::North, hall->lotWidth));
        EXPECT_EQ(sim::FacingOf(city, hall->frontage), 0);
        EXPECT_TRUE(hall->entrance == city.centre->corners[0] || hall->entrance == city.centre->corners[1]);
        EXPECT_GE(hall->rooms.size(), 7U);
        for (const sim::Room& room : hall->rooms) {
            EXPECT_EQ(room.kind, sim::RoomKind::CivicOffice) << room.name;
            EXPECT_GE(room.capacity, 2U) << room.name;
        }
        // REQ-308
        const sim::Building* station = city.FindBuilding(city.centre->station);
        ASSERT_NE(station, nullptr);
        EXPECT_EQ(sim::FacingOf(city, station->frontage), 2);
        EXPECT_TRUE(station->entrance == city.centre->corners[2] || station->entrance == city.centre->corners[3]);
        ASSERT_EQ(station->rooms.size(), 1U);
        EXPECT_EQ(station->rooms.front().kind, sim::RoomKind::StationHall);
        // REQ-311
        const sim::Building* square = city.FindBuilding(city.centre->square);
        ASSERT_NE(square, nullptr);
        EXPECT_EQ(square->style, sim::BuildingStyle::Square);
        EXPECT_EQ(square->frontage, sim::SquareFrontage(city));
        ASSERT_EQ(square->rooms.size(), 1U);
        EXPECT_EQ(square->rooms.front().kind, sim::RoomKind::Square);
        EXPECT_EQ(sim::BuildingsButCivic(city) + 3, city.buildings.size());
    }
}

// FR-033: years pass, and City Hall and its rooms are still its own.
TEST(Centre, CityHallIsNeverSoldClosedOrTakenDown) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 30, .settings = sim::TownSettings()});
    const sim::Building before = *world.State().city.FindBuilding(world.State().city.centre->cityHall);
    world.RunFor(90 * sim::kMinutesPerDay);
    const sim::WorldState& state = world.State();
    const auto office = std::ranges::find(state.economy.organizations, sim::OrganizationKind::Government,
                                          &sim::Organization::kind);
    ASSERT_NE(office, state.economy.organizations.end());
    const sim::Building* after = state.city.FindBuilding(before.id);
    ASSERT_NE(after, nullptr);
    EXPECT_EQ(after->floors, before.floors);
    ASSERT_EQ(after->rooms.size(), before.rooms.size());
    for (std::size_t room = 0; room < before.rooms.size(); ++room) {
        EXPECT_EQ(after->rooms[room].id, before.rooms[room].id);
        EXPECT_EQ(after->rooms[room].kind, before.rooms[room].kind);
        EXPECT_EQ(before.rooms[room].owner, office->id);
        EXPECT_EQ(after->rooms[room].owner, office->id);
    }
    sim::WorldState sold = state;
    const auto hall = std::ranges::find(sold.city.buildings, before.id, &sim::Building::id);
    hall->rooms.front().owner = sold.robots.front().id;
    EXPECT_FALSE(sim::ValidateWorldState(sold));
}

TEST(Centre, ASmallGridHasNoneAndIsValid) {
    const sim::City city = Generate(1, false, 20, 3);
    EXPECT_FALSE(city.centre.has_value());
    EXPECT_TRUE(sim::CentreLand(city).empty());
    EXPECT_TRUE(sim::ValidateCentre(city));
}

TEST(Centre, ABrokenCentreIsRefused) {
    const sim::City good = Generate(1, true, 30);
    sim::City city = good;
    city.centre->corners[1] = sim::NodeId{9999};
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    std::swap(city.centre->corners[0], city.centre->corners[1]);
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.centre->interchange = city.centre->corners[0];
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.centre->strip.x0 -= 5;
    EXPECT_FALSE(sim::ValidateCentre(city));
    // City Hall in another style, turned from the square, or not named.
    city = good;
    city.buildings.front().style = sim::BuildingStyle::Slab;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.front().frontage.offset += 1;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.front().rooms.front().kind = sim::RoomKind::Workspace;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.at(3).kind = sim::BuildingKind::Civic;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.at(3).style = sim::BuildingStyle::CentralStation;
    EXPECT_FALSE(sim::ValidateCentre(city));
    // The square with another room, another capacity or another lot.
    // REQ-311
    city = good;
    city.buildings.at(2).rooms.front().kind = sim::RoomKind::Bar;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.at(2).rooms.front().capacity += 1;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.at(2).lotWidth -= 1;
    EXPECT_FALSE(sim::ValidateCentre(city));
    // A building the city does not have would give the lot's land away.
    for (sim::EntityId sim::CityCentre::*building :
         {&sim::CityCentre::square, &sim::CityCentre::cityHall, &sim::CityCentre::station}) {
        city = good;
        (*city.centre).*building = sim::EntityId{999999};
        EXPECT_FALSE(sim::ValidateCentre(city));
    }
}
