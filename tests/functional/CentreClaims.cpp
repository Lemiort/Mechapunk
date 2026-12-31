// Claims about the civic centre of whole cities, on seeds 1 to 20.
// REQ-302

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "Functional.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr std::uint64_t kSeeds = 20;

// The square is a whole block with as many streets on one side as on the other
// (one more on the far side of a grid that has no middle block), and no
// building stands on the land kept for the centre.
void CheckCentre(const sim::City& city, functional::Problems& problems) {
    problems.Check(city.centre.has_value(), "no centre");
    if (!city.centre) {
        return;
    }
    const auto valid = sim::ValidateCentre(city);
    problems.Check(valid.has_value(), valid ? "" : valid.error());
    for (const bool columns : {true, false}) {
        std::set<std::int32_t> lines;
        for (const sim::CityNode& node : city.nodes) {
            lines.insert(columns ? node.x : node.z);
        }
        const sim::CityNode& low = city.nodes[city.centre->corners[0].value];
        const sim::CityNode& high = city.nodes[city.centre->corners[3].value];
        const auto before = std::distance(lines.begin(), lines.find(columns ? low.x : low.z));
        const auto after = std::distance(lines.find(columns ? high.x : high.z), lines.end()) - 1;
        problems.Check(before == after || before + 1 == after,
                       std::to_string(before) + " streets before the square, " + std::to_string(after) +
                           " after it");
    }
    for (const sim::Building& building : city.buildings) {
        const sim::LandRect lot =
            sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
        for (const sim::LandRect& kept : sim::CentreLand(city)) {
            problems.Check(!sim::Overlaps(lot, kept), building.name + " stands on the centre's land");
        }
    }
}

// How far along the way from `from` to `to` it enters and leaves the lot, both
// from 0 to 1; nothing when it passes beside it.
std::optional<std::pair<double, double>> Crossing(const sim::LandRect& lot, std::array<double, 2> from,
                                                  std::array<double, 2> to) {
    double enter = 0.0;
    double leave = 1.0;
    const std::array<std::array<double, 2>, 2> sides{{{static_cast<double>(lot.x0), static_cast<double>(lot.x1)},
                                                      {static_cast<double>(lot.z0), static_cast<double>(lot.z1)}}};
    for (std::size_t axis = 0; axis < 2; ++axis) {
        const double way = to[axis] - from[axis];
        if (way == 0.0) {
            if (from[axis] < sides[axis][0] || from[axis] > sides[axis][1]) {
                return std::nullopt;
            }
            continue;
        }
        const double one = (sides[axis][0] - from[axis]) / way;
        const double two = (sides[axis][1] - from[axis]) / way;
        enter = std::max(enter, std::min(one, two));
        leave = std::min(leave, std::max(one, two));
    }
    return enter < leave ? std::optional{std::pair{enter, leave}} : std::nullopt;
}

}  // namespace

// From a hundred meters over every crossing on the edge of a full-size city no
// home hides any of the clock. An office tower may: those are printed.
// SC-006 REQ-306
TEST(CentreClaims, NoHomeHidesTheClock) {
    functional::ExpectHoldsOn("the clock over the homes", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 10000});
        const sim::City& city = world.State().city;
        const double floorHeight = static_cast<double>(mechapunk::KitParams{}.floorHeight);
        const sim::Building& hall = *city.FindBuilding(city.centre->cityHall);
        const sim::LandRect lot = sim::LotRect(city, hall.frontage, hall.lotWidth, hall.lotDepth);
        // Both ends of every face, and the way it looks: before and behind on the
        // heads between the towers, and on their outer sides.
        struct FaceEnd {
            std::array<double, 2> at;
            std::array<double, 2> out;
        };
        std::vector<FaceEnd> ends;
        const std::array<double, 2> middle{(lot.x0 + lot.x1) * 0.5, (lot.z0 + lot.z1) * 0.5};
        for (const double sign : {-1.0, 1.0}) {
            const double front = ((lot.z1 - lot.z0) * 0.5) - mechapunk::kCityHallHeadMeters;
            const double flank = ((lot.x1 - lot.x0) * 0.5) + mechapunk::kCityHallPanelMeters;
            for (const double end : {-1.0, 1.0}) {
                const double reach = end * mechapunk::kClockRadiusMeters;
                ends.push_back({{middle[0] + reach, middle[1] + (sign * front)}, {0.0, sign}});
                ends.push_back({{middle[0] + (sign * flank), middle[1] + reach}, {sign, 0.0}});
            }
        }
        constexpr double kEye = 100.0;
        constexpr double kClockFoot = mechapunk::kClockHeightMeters - mechapunk::kClockRadiusMeters;
        for (const sim::Building& building : city.buildings) {
            problems.Check(building.kind != sim::BuildingKind::Habitat || building.floors < hall.floors,
                           building.name + " is as high as the tower");
        }
        const auto [west, east] = std::ranges::minmax(city.nodes, {}, &sim::CityNode::x);
        const auto [north, south] = std::ranges::minmax(city.nodes, {}, &sim::CityNode::z);
        std::size_t views = 0;
        std::set<std::string> offices;
        std::size_t hidden = 0;
        for (const sim::CityNode& node : city.nodes) {
            if (node.x != west.x && node.x != east.x && node.z != north.z && node.z != south.z) {
                continue;
            }
            ++views;
            bool office = false;
            const std::array<double, 2> eye{static_cast<double>(node.x), static_cast<double>(node.z)};
            for (const sim::Building& building : city.buildings) {
                if (building.id == hall.id) {
                    continue;
                }
                const sim::LandRect other = sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
                // The line of sight is lowest at one end of the lot or the other.
                const auto height = [&](double way) { return kEye + ((kClockFoot - kEye) * way); };
                const bool hides = std::ranges::any_of(ends, [&](const FaceEnd& end) {
                    if (((eye[0] - end.at[0]) * end.out[0]) + ((eye[1] - end.at[1]) * end.out[1]) <= 0.0) {
                        return false;  // The face looks the other way.
                    }
                    const auto crossing = Crossing(other, eye, end.at);
                    return crossing && building.floors * floorHeight >
                                           std::min(height(crossing->first), height(crossing->second));
                });
                if (!hides) {
                    continue;
                }
                if (building.kind == sim::BuildingKind::Habitat) {
                    problems.Check(false, building.name + " hides the clock");
                } else {
                    office = true;
                    offices.insert(building.name);
                }
            }
            hidden += office ? 1 : 0;
        }
        problems.Check(views > 0, "no crossing on the edge");
        if (hidden > 0) {
            std::string names;
            for (const std::string& name : offices) {
                names += (names.empty() ? "" : ", ") + name;
            }
            std::printf("  seed %llu: workplaces hide the clock from %zu of %zu crossings: %s\n",
                        static_cast<unsigned long long>(seed), hidden, views, names.c_str());
        }
        return problems;
    });
}

// SC-001
TEST(CentreClaims, EveryCityHasItsSquareInTheMiddle) {
    functional::ExpectHoldsOn("a square in the middle", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        CheckCentre(sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()})
                        .State()
                        .city,
                    problems);
        CheckCentre(sim::World::Generate({.seed = seed, .robots = 3000}).State().city, problems);
        return problems;
    });
}

// A town has some 4000 robots by then (REQ-318), more than it once had after
// 1000 days. It has its share of malls, cinemas and theaters by then, and
// workplaces of every special kind (specs/011-grown-specials, SC-001).
// SC-002 REQ-320
TEST(CentreClaims, ATownOfThousandsKeepsItsCentre) {
    functional::ExpectHoldsOn("the centre after 300 days", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        sim::World world =
            sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()});
        world.RunFor(300 * sim::kMinutesPerDay);
        CheckCentre(world.State().city, problems);
        const auto valid = sim::ValidateWorldState(world.State());
        problems.Check(valid.has_value(), valid ? "" : valid.error());
        const auto has = [&](sim::BuildingStyle style, std::size_t wanted) {
            const auto count = static_cast<std::size_t>(
                std::ranges::count(world.State().city.buildings, style, &sim::Building::style));
            problems.Check(count >= wanted, std::to_string(count) + " x " + std::string(sim::StyleName(style)) + " of " +
                                                std::to_string(wanted) + " for " +
                                                std::to_string(world.State().robots.size()) + " robots");
        };
        // The size it had ten days ago, for a site takes its nights.
        const auto robots = static_cast<std::size_t>(world.State().history.at(world.State().history.size() - 10).population);
        problems.Check(robots >= 3000, "stopped growing at " + std::to_string(robots) + " robots");
        has(sim::BuildingStyle::Mall, robots / 1500);
        has(sim::BuildingStyle::Cinema, robots / 2500);
        has(sim::BuildingStyle::Theater, robots / 2500);
        // Not a warehouse: that stands only while it pays (REQ-330).
        for (const auto style : {sim::BuildingStyle::MiniMarket, sim::BuildingStyle::PoliceStation, sim::BuildingStyle::Hospital,
                                 sim::BuildingStyle::Factory}) {
            has(style, 1);
        }
        return problems;
    });
}

// Whoever joins a city, a town that grows or one where robots only replace those
// that wore out, comes off a train.
// SC-003 REQ-309
TEST(CentreClaims, EverybodyWhoJoinsComesByTrain) {
    functional::ExpectHoldsOn("newcomers off the trains", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        for (const bool town : {true, false}) {
            sim::World world = town ? sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()})
                                    : sim::World::Generate({.seed = seed, .robots = 3000});
            const auto arrivals = sim::IntercityArrivals(world.State().settings.intercity);
            std::size_t came = 0;
            world.SetEventSink([&](const sim::SimEvent& event) {
                if (event.kind != sim::EventKind::Arrived) {
                    return;
                }
                ++came;
                problems.Check(std::ranges::contains(arrivals, sim::MinuteOfDay(event.tick)), "somebody came between two trains");
            });
            std::uint64_t last = world.State().robots.back().id.value;
            std::size_t joined = 0;
            for (sim::Tick minute = 0; minute < 60 * sim::kMinutesPerDay; ++minute) {
                world.RunFor(1);
                if (world.State().robots.back().id.value == last) {
                    continue;
                }
                for (auto robot = world.State().robots.rbegin(); robot != world.State().robots.rend() && robot->id.value > last; ++robot) {
                    ++joined;
                    problems.Check(!robot->route.empty() && robot->route.front().kind == sim::StepKind::Alight,
                                   robot->name + " did not come off a train");
                }
                last = world.State().robots.back().id.value;
            }
            problems.Check(joined == came && joined > 0, std::to_string(joined) + " joined and " + std::to_string(came) + " arrived");
            const auto valid = sim::ValidateWorldState(world.State());
            problems.Check(valid.has_value(), valid ? "" : valid.error());
        }
        return problems;
    });
}

// Where a line serves the centre it passes the square below ground and runs on
// both ways, and no ramp cuts a crossing, in towns of a year and full cities.
// SC-008 REQ-314
TEST(CentreClaims, TheMetroPassesTheSquareUnderground) {
    functional::ExpectHoldsOn("the metro under the square", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        for (const bool town : {true, false}) {
            sim::World world = town ? sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()})
                                    : sim::World::Generate({.seed = seed, .robots = 10000});
            world.RunFor((town ? 365 : 1) * sim::kMinutesPerDay);
            const sim::City& city = world.State().city;
            const auto valid = sim::ValidateWorldState(world.State());
            problems.Check(valid.has_value(), valid ? "" : valid.error());
            const sim::NodeId interchange = city.centre->interchange;
            std::set<bool> served;
            for (const sim::TransitLine& line : city.lines) {
                const auto node = [&](std::uint32_t station) { return city.stations[station].node; };
                const bool serves = std::ranges::contains(line.stations, interchange, node);
                if (serves) {
                    served.insert(line.level == 0);
                    problems.Check(node(line.stations.front()) != interchange && node(line.stations.back()) != interchange,
                                   "a line ends below the square");
                }
                bool below = false;
                for (const sim::TrackMove& move : line.cycle) {
                    const sim::TrackSegment& segment = city.guideway.segments[move.segment];
                    const sim::TrackPoint& a = city.guideway.nodes[segment.from.node];
                    const sim::TrackPoint& b = city.guideway.nodes[segment.to.node];
                    below = below || a.y < 0;
                    if (a.y == b.y || segment.metersPerMinute == sim::kCurveMetersPerMinute) {
                        continue;
                    }
                    for (const sim::CityNode& at : city.nodes) {
                        // Eleven meters is past the crossing street's pavement.
                        const double x = std::clamp(at.x * 1000.0, std::min(a.x, b.x) * 1.0, std::max(a.x, b.x) * 1.0);
                        const double z = std::clamp(at.z * 1000.0, std::min(a.z, b.z) * 1.0, std::max(a.z, b.z) * 1.0);
                        problems.Check(std::hypot(x - (at.x * 1000.0), z - (at.z * 1000.0)) > 11000.0,
                                       "a ramp at crossing " + std::to_string(at.id.value));
                    }
                }
                problems.Check(below == serves, "a line is below ground elsewhere, or not at the centre");
            }
            problems.Check(town || served.size() == 2, "a full city has two lines there");
            std::printf("  seed %llu %s: %zu lines, %zu ways under the square\n",
                        static_cast<unsigned long long>(seed), town ? "town" : "city", city.lines.size(), served.size());
        }
        return problems;
    });
}
