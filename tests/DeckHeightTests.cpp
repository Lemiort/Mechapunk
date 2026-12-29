// The metro below the centre: how high its track lies at every crossing, and
// the ramps between them (contracts/centre-geometry.md).
// REQ-314

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::City CityOf(std::uint64_t seed, std::uint32_t grid) {
    sim::CityParams params{.gridSize = grid, .residents = 300};
    params.city.plannedMetro = 1;  // Streets only: no line is laid.
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity(params, random, ids);
}

// Every crossing on the interchange's row (or column), in order along it.
std::vector<sim::CityNode> Axis(const sim::City& city, bool alongX) {
    const sim::CityNode& middle = city.nodes[city.centre->interchange.value];
    std::vector<sim::CityNode> axis;
    for (const sim::CityNode& node : city.nodes) {
        if (alongX ? node.z == middle.z : node.x == middle.x) {
            axis.push_back(node);
        }
    }
    std::ranges::sort(axis, {}, [&](const sim::CityNode& node) { return alongX ? node.x : node.z; });
    return axis;
}

// One track laid from end to end of an axis, right of the way it runs.
struct Laid {
    sim::Guideway guideway;
    std::vector<std::uint32_t> run;
};

Laid LayAxis(const sim::City& city, const std::vector<sim::CityNode>& axis, bool alongX, bool back) {
    Laid laid;
    const auto point = [&](const sim::CityNode& node) {
        const std::int32_t side = back ? -sim::kTrackOffsetMm : sim::kTrackOffsetMm;
        return sim::TrackPoint{.x = (node.x * 1000) - (alongX ? 0 : side),
                               .y = sim::DeckAt(city, node, alongX),
                               .z = (node.z * 1000) + (alongX ? side : 0)};
    };
    laid.guideway.nodes = {point(back ? axis.back() : axis.front()), point(back ? axis.front() : axis.back())};
    laid.run = sim::LayRun(city, laid.guideway, 0, 1);
    return laid;
}

}  // namespace

TEST(DeckHeight, TheMetroIsUndergroundRoundTheInterchangeOnly) {
    for (const std::uint32_t grid : {4U, 5U, 9U}) {
        const sim::City city = CityOf(1, grid);
        ASSERT_TRUE(city.centre.has_value());
        const auto& centre = *city.centre;
        const sim::CityNode& middle = city.nodes[centre.interchange.value];
        for (const sim::CityNode& node : city.nodes) {
            const bool behind = node.x == middle.x && node.z == middle.z + sim::kSquareBlockMeters;
            const std::int32_t row = node.id == centre.interchange || node.id == centre.corners[3] ? -8000 : 8000;
            const std::int32_t column = node.id == centre.interchange                ? -14000
                                        : node.id == centre.corners[0] || behind ? -6000
                                                                                     : 14000;
            EXPECT_EQ(sim::DeckAt(city, node, true), row) << "grid " << grid << " node " << node.id.value;
            EXPECT_EQ(sim::DeckAt(city, node, false), column) << "grid " << grid << " node " << node.id.value;
            EXPECT_EQ(sim::NoStationAt(city, node.id),
                      behind || node.id == centre.corners[0] || node.id == centre.corners[3]);
        }
    }
}

TEST(DeckHeight, WithoutACentreTheHeightsAreTheTwoDecks) {
    sim::City city = CityOf(1, 4);
    city.centre.reset();
    for (const sim::CityNode& node : city.nodes) {
        EXPECT_EQ(sim::DeckAt(city, node, true), sim::kLevelDeckMm[0]);
        EXPECT_EQ(sim::DeckAt(city, node, false), sim::kLevelDeckMm[1]);
        EXPECT_FALSE(sim::NoStationAt(city, node.id));
    }
}

// Followed metre by metre: at its height and level at every crossing, never
// too steep, and without a step or a kink between its pieces.
TEST(DeckHeight, RampsJoinTheCrossingsWithinTheGrade) {
    double steepest = 0.0;
    for (const std::uint64_t seed : {1U, 2U, 3U}) {
        for (const std::uint32_t grid : {7U, 8U}) {
            const sim::City city = CityOf(seed, grid);
            for (const bool alongX : {true, false}) {
                for (const bool back : {false, true}) {
                    const auto axis = Axis(city, alongX);
                    const Laid laid = LayAxis(city, axis, alongX, back);
                    ASSERT_GT(laid.run.size(), 6U);
                    sim::TrackPose last;
                    bool first = true;
                    for (const std::uint32_t segment : laid.run) {
                        const double length = laid.guideway.segments[segment].lengthMm;
                        for (double mm = 0.0; mm <= length; mm += 500.0) {
                            const auto pose = sim::PoseAt(laid.guideway, {.segment = segment, .forward = true}, mm);
                            const double along = std::hypot(pose.dx, pose.dz);
                            const double grade = std::abs(pose.dy) / along;
                            steepest = std::max(steepest, grade);
                            if (!first) {
                                EXPECT_LT(std::hypot(pose.x - last.x, pose.y - last.y, pose.z - last.z), 1.1);
                                EXPECT_LT(std::abs(pose.dy - last.dy), 0.01) << "a kink";
                            }
                            first = false;
                            last = pose;
                            for (const sim::CityNode& node : axis) {
                                const double off = std::abs(alongX ? pose.x - node.x : pose.z - node.z);
                                if (off < 14.0) {
                                    EXPECT_NEAR(pose.y * 1000.0, sim::DeckAt(city, node, alongX), 1.0);
                                    EXPECT_NEAR(grade, 0.0, 0.001);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    EXPECT_LE(steepest * 1000.0, sim::kSteepestPerMille);
    EXPECT_GT(steepest, 0.10) << "the ramps were followed";
}

// A street of level crossings keeps its one segment.
TEST(DeckHeight, LevelTrackIsOnePiece) {
    const sim::City city = CityOf(1, 8);
    sim::Guideway guideway;
    const sim::CityNode& a = city.nodes[0];
    const sim::CityNode& b = city.nodes[7];
    guideway.nodes = {{.x = a.x * 1000, .y = 8000, .z = (a.z * 1000) + 1800},
                      {.x = b.x * 1000, .y = 8000, .z = (b.z * 1000) + 1800}};
    EXPECT_EQ(sim::LayRun(city, guideway, 0, 1).size(), 1U);
}

// A generated city's lines dive below the centre as well: those that pass the
// interchange stop there and run on, nothing stops between the ramps, and what
// is laid passes the checks of a load.
TEST(DeckHeight, GeneratedLinesPassUnderTheCentre) {
    for (std::uint32_t grid = 4; grid <= 10; ++grid) {
        for (const std::int64_t spacing : {2, 1, 3, 4}) {
            sim::CityParams params{.gridSize = grid, .residents = 300};
            params.city.stationSpacing = spacing;
            sim::Pcg32 random = sim::Pcg32::FromSeed(grid);
            sim::EntityIdAllocator ids;
            const sim::City city = sim::GenerateCity(params, random, ids);
            const auto valid = sim::ValidateGuideway(city);
            ASSERT_TRUE(valid.has_value()) << "grid " << grid << ": " << valid.error();
            for (const sim::Station& station : city.stations) {
                EXPECT_FALSE(sim::NoStationAt(city, station.node)) << "grid " << grid;
            }
            int through = 0;
            for (const sim::TransitLine& line : city.lines) {
                const auto node = [&](std::uint32_t station) { return city.stations[station].node; };
                EXPECT_NE(node(line.stations.front()), city.centre->interchange) << "grid " << grid;
                EXPECT_NE(node(line.stations.back()), city.centre->interchange) << "grid " << grid;
                through += std::ranges::contains(line.stations, city.centre->interchange, node) ? 1 : 0;
            }
            EXPECT_EQ(through, grid >= 6 ? 2 : 1) << "grid " << grid;
            const bool below = std::ranges::any_of(city.guideway.nodes, [](const sim::TrackPoint& p) { return p.y < 0; });
            EXPECT_TRUE(below) << "grid " << grid;
            const std::vector<bool> carries = sim::BlocksWithTrack(city);
            for (std::size_t street = 0; street != city.edges.size(); ++street) {
                EXPECT_FALSE(carries[street] && sim::ClosedToMetro(city, city.edges[street]))
                    << "grid " << grid << " spacing " << spacing << " street " << street;
            }
        }
    }
}

// A load refuses track that meets the street at a crossing, or is too steep.
TEST(DeckHeight, TrackThroughTheStreetIsRefused) {
    sim::CityParams params{.gridSize = 8, .residents = 300};
    sim::Pcg32 random = sim::Pcg32::FromSeed(1);
    sim::EntityIdAllocator ids;
    const sim::City good = sim::GenerateCity(params, random, ids);
    ASSERT_TRUE(sim::ValidateGuideway(good).has_value());

    sim::City sunk = good;
    for (sim::TrackPoint& point : sunk.guideway.nodes) {
        point.y = 2000;
    }
    for (sim::TrackSegment& segment : sunk.guideway.segments) {
        segment.control1.y = segment.control2.y = 2000;
        segment.lengthMm = sim::LayLength(sunk.guideway.nodes[segment.from.node], segment.control1,
                                          segment.control2, sunk.guideway.nodes[segment.to.node]);
    }
    for (sim::TransitLine& line : sunk.lines) {
        for (sim::LineStop& stop : line.stops) {
            stop.atMm = stop.move == 0 && stop.atMm == 0 ? 0 : sunk.guideway.segments[line.cycle[stop.move].segment].lengthMm;
        }
    }
    for (sim::Platform& platform : sunk.guideway.platforms) {
        platform.centerMm = std::min(platform.centerMm, sunk.guideway.segments[platform.segment].lengthMm);
    }
    const auto low = sim::ValidateGuideway(sunk);
    ASSERT_FALSE(low.has_value());
    EXPECT_NE(low.error().find("meets the street"), std::string::npos) << low.error();

    // The steep middle of a ramp, made a third steeper.
    sim::City steep = good;
    bool found = false;
    for (sim::TrackSegment& segment : steep.guideway.segments) {
        sim::TrackPoint& a = steep.guideway.nodes[segment.from.node];
        const sim::TrackPoint& b = steep.guideway.nodes[segment.to.node];
        const double run = std::hypot(b.x - a.x, b.z - a.z);
        if (segment.metersPerMinute == sim::kCurveMetersPerMinute || std::abs(b.y - a.y) < 0.1 * run) {
            continue;
        }
        a.y += (a.y - b.y) / 3;
        segment = sim::Straight(steep.guideway, segment.from, segment.to);
        for (sim::TrackSegment& each : steep.guideway.segments) {
            each.lengthMm = sim::LayLength(steep.guideway.nodes[each.from.node], each.control1, each.control2,
                                           steep.guideway.nodes[each.to.node]);
        }
        found = true;
        break;
    }
    ASSERT_TRUE(found);
    const auto refused = sim::ValidateGuideway(steep);
    ASSERT_FALSE(refused.has_value());
    EXPECT_NE(refused.error().find("steeper"), std::string::npos) << refused.error();
}

// Riders leave the metro below the centre by the square or by the station's
// hall, whichever lies toward where they go.
TEST(DeckHeight, RidersLeaveByTheSquareOrTheHall) {
    const sim::City city = CityOf(1, 8);
    const auto& centre = *city.centre;
    const sim::Building& square = *city.FindBuilding(centre.square);
    const sim::Building& hall = *city.FindBuilding(centre.station);
    EXPECT_EQ(sim::CentreWayOut(city, centre.interchange, square), centre.square);
    EXPECT_EQ(sim::CentreWayOut(city, centre.interchange, hall), centre.station);
    sim::Building goal;
    for (const sim::CityNode& node : city.nodes) {
        goal.entrance = node.id;
        const bool south = node.z > city.nodes[centre.interchange.value].z;
        EXPECT_EQ(sim::CentreWayOut(city, centre.interchange, goal), south ? centre.station : centre.square);
        if (node.id != centre.interchange) {
            EXPECT_FALSE(sim::CentreWayOut(city, node.id, goal).IsValid());
        }
    }
}

// The routes robots walk name that way out, both ways, and only at the
// interchange.
TEST(DeckHeight, RoutesNameTheWayOutBelowTheCentre) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 3000});
    const auto& centre = *world.State().city.centre;
    int bySquare = 0;
    int byHall = 0;
    for (int step = 0; step < 48; ++step) {
        world.RunFor(30);
        const sim::City& city = world.State().city;
        for (const sim::Robot& robot : world.State().robots) {
            for (const sim::RouteStep& part : robot.route) {
                if (part.kind != sim::StepKind::StationStairs) {
                    continue;
                }
                const auto station = city.guideway.platforms[part.platform].station;
                const bool here = city.stations[station].node == centre.interchange;
                ASSERT_EQ(part.building.IsValid(), here);
                bySquare += part.building == centre.square && here ? 1 : 0;
                byHall += part.building == centre.station && here ? 1 : 0;
            }
        }
    }
    EXPECT_GT(bySquare, 0);
    EXPECT_GT(byHall, 0);
}

// No depot stands beside a ramp or the tunnel, where no track can branch off.
TEST(DeckHeight, DepotsKeepOffTheRamps) {
    int depots = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        sim::CityParams params{.gridSize = 7, .residents = 300};
        sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
        sim::EntityIdAllocator ids;
        const sim::City city = sim::GenerateCity(params, random, ids);
        for (const sim::TransitLine& line : city.lines) {
            if (!line.depot.IsValid()) {
                continue;
            }
            ++depots;
            EXPECT_FALSE(line.fromDepot.empty()) << "seed " << seed;
            const sim::Frontage& street = city.FindBuilding(line.depot)->frontage;
            for (const sim::NodeId end : {street.from, street.to}) {
                EXPECT_GT(sim::DeckAt(city, city.nodes[end.value], line.level == 0), 0) << "seed " << seed;
            }
        }
    }
    EXPECT_GT(depots, 12);
}

// A save whose stairs lead to any other building is refused.
TEST(DeckHeight, StairsToAnotherBuildingAreRefused) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 3000});
    const sim::NodeId interchange = world.State().city.centre->interchange;
    int tried = 0;
    for (int step = 0; step < 48 && tried == 0; ++step) {
        world.RunFor(30);
        sim::WorldState state = world.State();
        for (sim::Robot& robot : state.robots) {
            for (sim::RouteStep& part : robot.route) {
                if (part.kind != sim::StepKind::StationStairs || tried != 0) {
                    continue;
                }
                const auto station = state.city.guideway.platforms[part.platform].station;
                if (state.city.stations[station].node != interchange) {
                    continue;
                }
                ASSERT_TRUE(sim::ValidateRoutes(state).has_value());
                const sim::EntityId right = part.building;
                for (const sim::EntityId wrong : {sim::EntityId{}, state.city.centre->cityHall}) {
                    part.building = wrong;
                    EXPECT_FALSE(sim::ValidateRoutes(state).has_value());
                }
                part.building = right;
                ++tried;
            }
        }
    }
    EXPECT_EQ(tried, 1);
}
