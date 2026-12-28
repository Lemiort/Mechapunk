// The intercity line: its track from the central station out of the city, and
// the timetable of the trains on it.
// REQ-308

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/CentreSettings.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace sim = mechapunk::sim;

namespace {

using Phase = sim::IntercityTrain::Phase;

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::CityParams params{.gridSize = 0, .residents = residents};
    params.city.seedTown = residents < 100 ? 1 : 0;
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity(params, random, ids);
}

// Where the middle of a train is, off the track.
sim::TrackPose PoseOf(const sim::IntercityLine& line, const sim::IntercityTrain& train) {
    const std::vector<sim::TrackMove> way =
        sim::IntercityWay(train.platform, train.phase == Phase::Leaving);
    double along = train.alongMm;
    for (const sim::TrackMove& move : way) {
        const double length = line.track.segments.at(move.segment).lengthMm;
        if (along <= length || move == way.back()) {
            return sim::PoseAt(line.track, move, along);
        }
        along -= length;
    }
    return {};
}

}  // namespace

TEST(Intercity, TheTrackRunsStraightAndLevelOutOfTheStationAlongItsStrip) {
    for (const std::uint32_t residents : {30U, 1500U}) {
        const sim::City city = Generate(3, residents);
        ASSERT_TRUE(city.intercity.has_value());
        const sim::LandRect& strip = city.centre->strip;
        const std::int32_t square = city.nodes[city.centre->corners[2].value].z;
        for (const sim::TrackPoint& node : city.intercity->track.nodes) {
            EXPECT_EQ(node.y, 14000);
            EXPECT_GT(node.x, strip.x0 * 1000);
            EXPECT_LT(node.x, strip.x1 * 1000);
            EXPECT_GT(node.z, square * 1000) << "north of the station's street";
            EXPECT_LE(node.z, strip.z1 * 1000);
        }
        // The curves of the crossovers stay in the strip and level too.
        for (std::uint32_t segment = 0; segment < city.intercity->track.segments.size(); ++segment) {
            const double length = city.intercity->track.segments[segment].lengthMm;
            for (double share = 0.0; share <= 1.0; share += 0.1) {
                const sim::TrackPose pose = sim::PoseAt(city.intercity->track, {.segment = segment}, length * share);
                EXPECT_NEAR(pose.y, 14.0, 1e-6);
                EXPECT_GT(pose.dz, 0.95) << "segment " << segment;
                EXPECT_GT(pose.x, strip.x0);
                EXPECT_LT(pose.x, strip.x1);
            }
        }
    }
}

TEST(Intercity, EveryWayIsTrackThatHangsTogether) {
    const sim::City city = Generate(3, 30);
    const sim::Guideway& track = city.intercity->track;
    for (const std::uint32_t platform : {0U, 1U}) {
        for (const bool leaving : {false, true}) {
            const std::vector<sim::TrackMove> way = sim::IntercityWay(platform, leaving);
            for (std::size_t next = 1; next < way.size(); ++next) {
                const std::vector<sim::TrackMove> on = sim::NextMoves(track, way[next - 1]);
                EXPECT_TRUE(std::ranges::find(on, way[next]) != on.end()) << platform << leaving << next;
            }
            // Its end at the station is its own platform's.
            EXPECT_EQ((leaving ? way.front() : way.back()).segment, track.platforms.at(platform).segment);
        }
    }
}

TEST(Intercity, MetroLinesAndStreetsPassBelow) {
    // Row lines run at the lower level: a train 4 m high on it stays under the
    // viaduct, 0.8 m thick.
    EXPECT_LE(sim::kLevelDeckMm[0] + 4000 + 800, sim::kLevelDeckMm[1]);
    bool crossed = false;
    for (std::uint32_t seed = 1; seed <= 5; ++seed) {
        const sim::City city = Generate(seed, 1500);
        ASSERT_FALSE(city.lines.empty());
        const sim::LandRect& strip = city.centre->strip;
        for (const sim::TransitLine& line : city.lines) {
            for (const sim::TrackMove& move : line.cycle) {
                const sim::TrackSegment& segment = city.guideway.segments[move.segment];
                const sim::TrackPoint& a = city.guideway.nodes[segment.from.node];
                const sim::TrackPoint& b = city.guideway.nodes[segment.to.node];
                const bool over = std::min(a.x, b.x) < strip.x1 * 1000 && std::max(a.x, b.x) > strip.x0 * 1000 &&
                                  std::max(a.z, b.z) > strip.z0 * 1000;
                crossed = crossed || over;
                EXPECT_TRUE(!over || (a.y == sim::kLevelDeckMm[0] && b.y == a.y)) << "seed " << seed;
            }
        }
    }
    EXPECT_TRUE(crossed) << "no line crosses the strip in any of the cities";
}

TEST(Intercity, TrainsComeByTheTimetableAndLeaveTheOtherWay) {
    const sim::City city = Generate(3, 30);
    const sim::IntercityLine& line = *city.intercity;
    const sim::IntercitySettings settings;
    EXPECT_EQ(sim::IntercityArrivals(settings), (std::vector<std::uint32_t>{420, 600, 780, 960, 1140, 1320}));
    EXPECT_FALSE(sim::IntercityTrainAt(line, settings, 0.0));
    EXPECT_FALSE(sim::IntercityTrainAt(line, settings, 500.0));
    for (const std::uint32_t train : {0U, 1U}) {
        const double arrival = 420.0 + (180.0 * train);
        const auto standing = sim::IntercityTrainAt(line, settings, arrival + 10.0);
        ASSERT_TRUE(standing.has_value());
        EXPECT_EQ(standing->phase, Phase::Standing);
        EXPECT_EQ(standing->platform, train);
        EXPECT_DOUBLE_EQ(standing->doors, 1.0);
        const sim::TrackPose platform = PoseOf(line, *standing);
        EXPECT_NEAR(platform.x, ((city.centre->strip.x0 + city.centre->strip.x1) / 2) + (train == 0 ? 5 : -5), 0.01);
        // In on the eastern track, out on the western, facing the other way.
        const auto coming = sim::IntercityTrainAt(line, settings, arrival - 3.0);
        const auto going = sim::IntercityTrainAt(line, settings, arrival + 20.0 + 3.0);
        ASSERT_TRUE(coming && going);
        EXPECT_GT(PoseOf(line, *coming).x, PoseOf(line, *going).x + 9.0);
        EXPECT_LT(PoseOf(line, *coming).dz, 0.0);
        EXPECT_GT(PoseOf(line, *going).dz, 0.0);
        EXPECT_DOUBLE_EQ(coming->doors, 0.0);
        EXPECT_DOUBLE_EQ(going->doors, 0.0);
    }
}

TEST(Intercity, ATrainMovesWithoutAJumpFromTheFarEndAndBack) {
    const sim::City city = Generate(3, 30);
    const sim::IntercityLine& line = *city.intercity;
    const double farEnd = city.centre->strip.z1;
    std::optional<sim::TrackPose> last;
    std::size_t trains = 0;
    constexpr double kStep = 0.01;
    for (double minute = 0.0; minute < 1440.0; minute += kStep) {
        const auto train = sim::IntercityTrainAt(line, {}, minute);
        if (!train) {
            EXPECT_TRUE(!last || last->z > farEnd - 11.0) << "vanished at " << minute;
            last.reset();
            continue;
        }
        const sim::TrackPose pose = PoseOf(line, *train);
        if (last) {
            EXPECT_LE(std::hypot(pose.x - last->x, pose.z - last->z), (sim::kIntercityMetersPerMinute * kStep) + 0.05)
                << "at " << minute;
        } else {
            EXPECT_GT(pose.z, farEnd - 11.0) << "appeared at " << minute;
            ++trains;
        }
        last = pose;
    }
    EXPECT_EQ(trains, 6U);
}

TEST(Intercity, TheTimetableHoldsAtBothEndsOfEverySetting) {
    const sim::City city = Generate(3, 30);
    for (const std::int64_t trains : {1, 24}) {
        for (const std::int64_t first : {240, 1200}) {
            for (const std::int64_t between : {60, 720}) {
                for (const std::int64_t stand : {5, 45}) {
                    const sim::IntercitySettings settings{.trainsPerDay = trains,
                                                          .firstArrivalMinute = first,
                                                          .minutesBetween = between,
                                                          .standMinutes = stand};
                    const std::vector<std::uint32_t> arrivals = sim::IntercityArrivals(settings);
                    ASSERT_FALSE(arrivals.empty());
                    EXPECT_LE(arrivals.size(), static_cast<std::size_t>(trains));
                    // Each is gone before the next comes, and before midnight.
                    EXPECT_FALSE(sim::IntercityTrainAt(*city.intercity, settings, 0.0));
                    EXPECT_FALSE(sim::IntercityTrainAt(*city.intercity, settings, 1440.0));
                    for (const std::uint32_t arrival : arrivals) {
                        const double left = arrival + static_cast<double>(stand);
                        EXPECT_FALSE(sim::IntercityTrainAt(*city.intercity, settings, arrival - sim::kIntercityRunMinutes));
                        EXPECT_FALSE(sim::IntercityTrainAt(*city.intercity, settings, left + sim::kIntercityRunMinutes));
                        const auto standing = sim::IntercityTrainAt(*city.intercity, settings, arrival);
                        ASSERT_TRUE(standing.has_value());
                        EXPECT_EQ(standing->phase, Phase::Standing);
                    }
                }
            }
        }
    }
    // The names and ranges of data-model.md.
    sim::SimSettings settings;
    EXPECT_TRUE(sim::ApplySetting(settings, "intercity.trainsPerDay", 24));
    EXPECT_FALSE(sim::ApplySetting(settings, "intercity.trainsPerDay", 0));
    EXPECT_FALSE(sim::ApplySetting(settings, "intercity.firstArrivalMinute", 239));
    EXPECT_FALSE(sim::ApplySetting(settings, "intercity.minutesBetween", 59));
    EXPECT_FALSE(sim::ApplySetting(settings, "intercity.standMinutes", 46));
}

TEST(Intercity, ALineThatIsNotTheStationsIsRefused) {
    const sim::City good = Generate(3, 30);
    ASSERT_TRUE(sim::ValidateCentre(good)) << sim::ValidateCentre(good).error();
    sim::City city = good;
    city.intercity.reset();
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.intercity->track.nodes[3].y = 8000;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.intercity->track.segments[0].lengthMm += 1000;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.intercity->track.platforms.pop_back();
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.buildings.at(1).rooms.front().kind = sim::RoomKind::CivicOffice;
    EXPECT_FALSE(sim::ValidateCentre(city));
    city = good;
    city.centre.reset();
    std::erase_if(city.buildings, [](const sim::Building& building) { return building.kind == sim::BuildingKind::Civic; });
    EXPECT_FALSE(sim::ValidateCentre(city)) << "a line without a centre";
    city.intercity.reset();
    EXPECT_TRUE(sim::ValidateCentre(city));
}
