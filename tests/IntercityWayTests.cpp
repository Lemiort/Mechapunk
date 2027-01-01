// Where the intercity trains are drawn in the city, and where they leave it.
// REQ-308

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>

#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "IntercityWay.hpp"
#include "StationHall.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/CentreSettings.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"

using namespace mechapunk;
using glm::vec3;

namespace {

const sim::City& Town() {
    static const sim::City town = [] {
        sim::CityParams params{.gridSize = 0, .residents = 30};
        params.city.seedTown = 1;
        sim::Pcg32 random = sim::Pcg32::FromSeed(4);
        sim::EntityIdAllocator ids;
        return sim::GenerateCity(params, random, ids);
    }();
    return town;
}

float HallMiddle() {
    const sim::City& town = Town();
    const sim::Building& station = *town.FindBuilding(town.centre->station);
    const sim::LandRect lot = sim::LotRect(town, station.frontage, station.lotWidth, station.lotDepth);
    return static_cast<float>(lot.z0 + lot.z1) * 0.5F;
}

float FarEnd() { return static_cast<float>(Town().centre->strip.z1); }

}  // namespace

TEST(IntercityWay, TheMouthStandsAtTheEdgeOfTheGroundButNeverPastTheTrack) {
    // A small city: the portal's back stands at the edge.
    EXPECT_FLOAT_EQ(TunnelMouth(700.0F, 4200.0F, {}) + kPortalMeters, 700.0F);
    // One that reaches past the track: a whole train still waits behind.
    for (const float ground : {4200.0F, 9000.0F}) {
        const float mouth = TunnelMouth(ground, 4200.0F, {});
        EXPECT_FLOAT_EQ(mouth + kPortalMeters, 4200.0F - kIntercityTrainMeters);
        EXPECT_FLOAT_EQ(mouth, TunnelMouth(ground + 500.0F, 4200.0F, {}));
    }
}

TEST(IntercityWay, ThePortalStandsInNoStreetAndOnItsOwnLand) {
    // The city's own streets behind the station cross the strip.
    const std::vector<float> across = StreetsAcross(Town());
    EXPECT_FALSE(across.empty());
    // Streets a block apart, wherever the track ends among them.
    for (float shift = 0.0F; shift < 90.0F; shift += 1.0F) {
        std::vector<float> streets;
        for (float z = 200.0F + shift; z < 5000.0F; z += 90.0F) {
            streets.push_back(z);
        }
        const float mouth = TunnelMouth(9000.0F, 4200.0F, streets);
        EXPECT_LE(mouth, TunnelMouth(9000.0F, 4200.0F, {}));
        EXPECT_GT(mouth, 4000.0F);
        for (const float street : streets) {
            EXPECT_TRUE(mouth + kPortalMeters <= street - kStreetClearMeters || mouth >= street + kStreetClearMeters);
        }
    }
    const sim::LandRect& strip = Town().centre->strip;
    for (const ObjectDraw& draw : PortalDraws()) {
        EXPECT_LE(std::abs(draw.transform.position.x) + (draw.transform.scale.x * 0.5F),
                  (static_cast<float>(strip.x1 - strip.x0) * 0.5F) + 0.001F);
    }
}

TEST(IntercityWay, TheHallsRoomIsAllOfItsLot) {
    const sim::Building& station = *Town().FindBuilding(Town().centre->station);
    const std::vector<RoomPlan> rooms = RoomsOfFloor(station, ReplanInterior(station, {}), 0);
    ASSERT_EQ(rooms.size(), 1U);
    EXPECT_FLOAT_EQ(rooms.front().maximum.x - rooms.front().minimum.x, static_cast<float>(station.lotWidth));
    EXPECT_FLOAT_EQ(rooms.front().maximum.z - rooms.front().minimum.z, static_cast<float>(station.lotDepth));
}

TEST(IntercityWay, ATrainStandsAtItsPlatformInTheHall) {
    const sim::IntercitySettings settings;
    for (const std::size_t platform : {0U, 1U}) {
        const auto train = sim::IntercityTrainAt(*Town().intercity, settings, 430.0 + (180.0 * static_cast<double>(platform)));
        ASSERT_TRUE(train.has_value());
        const IntercityPoses cars = PosesOf(*Town().intercity, *train, FarEnd());
        const vec3 middle = (cars.front().position + cars.back().position) * 0.5F;
        const auto& strip = Town().centre->strip;
        EXPECT_NEAR(middle.z, HallMiddle() + kStationTrainZ, 0.02F);
        // The tracks the hall draws are the ones laid: platform 0 is the eastern.
        EXPECT_NEAR(middle.x - (static_cast<float>(strip.x0 + strip.x1) * 0.5F), kStationTracks.at(1 - platform), 0.02F);
        EXPECT_NEAR(middle.y, kStationTrackMeters, 0.001F);
        // Its doors open toward the platform between the tracks.
        const TrainChoice choice = ChoiceOf(*train);
        EXPECT_FLOAT_EQ(choice.doors, 1.0F);
        const vec3 forward = cars.front().forward;
        const vec3 right{-forward.z, 0.0F, forward.x};
        const float toMiddle = platform == 0 ? -1.0F : 1.0F;
        EXPECT_GT(right.x * toMiddle * (choice.side == 0 ? 1.0F : -1.0F), 0.9F);
    }
}

TEST(IntercityWay, NoCarIsSeenToAppearOrVanish) {
    const sim::IntercitySettings settings;
    const auto half = [](std::size_t car) { return (kIntercityCars.at(car).cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F; };
    constexpr double kStep = 0.005;
    constexpr float kStepMeters = 5.5F;  // A little over a step at 1000 m a minute.
    for (const float ground : {700.0F, 9000.0F}) {
        const float mouth = TunnelMouth(ground, FarEnd(), {});
        // Where each car was drawn the step before, if it was.
        std::vector<std::optional<float>> last(kIntercityCars.size());
        std::size_t appeared = 0;
        std::size_t vanished = 0;
        for (double minute = 410.0; minute < 640.0; minute += kStep) {
            const auto train = sim::IntercityTrainAt(*Town().intercity, settings, minute);
            std::vector<std::optional<float>> now(kIntercityCars.size());
            if (train) {
                const IntercityPoses cars = PosesOf(*Town().intercity, *train, mouth);
                for (std::size_t index = 0; index < cars.size(); ++index) {
                    const float z = cars.at(index).position.z;
                    if (cars.at(index).hidden) {
                        // Nothing of it would be seen from the city.
                        EXPECT_GE(z - half(index), mouth);
                    } else {
                        now[index] = z;
                        // One that is drawn does not stick out of the portal's back.
                        EXPECT_LT(z + half(index), mouth + kPortalMeters);
                    }
                }
            }
            for (std::size_t index = 0; index < now.size(); ++index) {
                if (now[index].has_value() == last[index].has_value()) {
                    continue;
                }
                // It comes and goes inside the portal, to a step's way.
                const float z = now[index] ? *now[index] : *last[index];
                EXPECT_GE(z - half(index), mouth - kStepMeters) << "car " << index << " at minute " << minute;
                ++(now[index] ? appeared : vanished);
            }
            last = now;
        }
        // A whole train came and went at the least.
        EXPECT_GE(appeared, 4U);
        EXPECT_GE(vanished, 4U);
    }
}

TEST(IntercityWay, TheCarsFollowTheCrossoverCoupled) {
    const sim::IntercitySettings settings;
    float turned = 0.0F;
    for (double minute = 415.0; minute < 640.0; minute += 0.01) {
        const auto train = sim::IntercityTrainAt(*Town().intercity, settings, minute);
        if (!train) {
            continue;
        }
        const IntercityPoses cars = PosesOf(*Town().intercity, *train, FarEnd());
        for (std::size_t next = 1; next < cars.size(); ++next) {
            const auto half = [](std::size_t car) { return (kIntercityCars.at(car).cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F; };
            const vec3 back = cars.at(next - 1).position - (cars.at(next - 1).forward * half(next - 1));
            const vec3 front = cars.at(next).position + (cars.at(next).forward * half(next));
            ASSERT_LT(glm::distance(back, front), 0.6F) << "at minute " << minute;
            turned = std::max(turned, std::abs(cars.at(next).forward.x));
        }
    }
    EXPECT_GT(turned, 0.1F) << "no train took a crossover";
}

TEST(IntercityWay, ThePortalLetsBothTracksIn) {
    for (const ObjectDraw& draw : PortalDraws()) {
        const vec3 low = draw.transform.position - vec3{draw.transform.scale.x * 0.5F, 0.0F, draw.transform.scale.z * 0.5F};
        const vec3 high = low + draw.transform.scale;
        if (low.z > kPortalMeters - 2.0F) {
            continue;  // The dark at its back.
        }
        const float half = kStationTracks.back() + kIntercityHalfWidthMeters;
        const bool clear = high.x < -half || low.x > half || high.y < kStationTrackMeters - 0.8F ||
                           low.y > kStationTrackMeters + 5.0F;
        EXPECT_TRUE(clear);
    }
}

// REQ-344: a car keeps its number, so it never leaps along its train, and 0 is
// the one at the buffers.
TEST(IntercityWay, ACarKeepsItsNumberAsTheTrainLeavesBackward) {
    const sim::IntercitySettings settings;
    const auto last = static_cast<std::uint32_t>(kIntercityCars.size()) - 1U;
    for (std::uint32_t car = 0; car <= last; ++car) {
        std::optional<vec3> before;
        bool left = false;
        for (double minute = 415.0; minute < 460.0; minute += 0.005) {
            const auto train = sim::IntercityTrainAt(*Town().intercity, settings, minute);
            if (!train || train->train != 0) {
                before.reset();
                continue;
            }
            left = left || train->phase == sim::IntercityTrain::Phase::Leaving;
            const IntercityPoses cars = PosesOf(*Town().intercity, *train, FarEnd());
            const vec3 at = cars.at(IntercityCarNumber(*train, car)).position;
            if (before) {
                ASSERT_LT(glm::distance(at, *before), 6.0F) << "car " << car << " at " << minute;
            }
            before = at;
            if (car > 0) {
                ASSERT_GT(at.z, cars.at(IntercityCarNumber(*train, 0)).position.z) << minute;
            }
        }
        EXPECT_TRUE(left);
    }
}
