// The points of a robot's route that come from the guideway and from a train's
// cars (task O, step O3c2): a platform's frame, its stairs at both ends, the
// spot a rider waits at, its place in a car, and the door it steps through.
// RouteWalks.hpp leans on the view's internal constants, so this test reads the
// same numbers the geometry does.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_set>
#include <vector>

#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "RouteWalks.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
namespace route = mechapunk::route_detail;

namespace {

constexpr float kMeters = mechapunk::CityView::kUnitsPerMeter;  // World units.

}  // namespace

TEST(RouteWalks, APlatformsStairsStandAtBothOfItsEnds) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.guideway.platforms.empty());
    const std::uint32_t platform = 0;
    const auto frame = route::PlatformFrameOf(city, platform);
    // The platform stands on the top of its track: a level 0 line's deck is
    // 8 m over the street, a level 1 line's 14 m.
    const auto deck = frame.middle.y / kMeters;
    EXPECT_TRUE(deck == 8.0F || deck == 14.0F) << deck;
    // Its two ends are 28 m apart along it, and both tops are on its deck.
    const auto behind = route::StairsOf(city, platform, -1.0F);
    const auto ahead = route::StairsOf(city, platform, 1.0F);
    EXPECT_NEAR(ahead.top.y, frame.middle.y, 1e-3F);
    EXPECT_NEAR(behind.top.y, frame.middle.y, 1e-3F);
    EXPECT_NEAR(glm::distance(ahead.top, behind.top),
                2.0F * mechapunk::kPlatformHalfLength * kMeters, 1e-3F);
    // The bottoms stand at street height on the platform's side of the track,
    // and the stairs run along the platform past its end: 1.5 m out for every
    // meter they climb, kStairsAcross out from the track itself.
    EXPECT_NEAR(behind.bottom.y, mechapunk::kStreetHeight, 1e-3F);
    const glm::vec3 run{ahead.top.x - ahead.bottom.x, 0.0F, ahead.top.z - ahead.bottom.z};
    EXPECT_NEAR(glm::length(run), 1.5F * frame.middle.y, 1e-3F);
    EXPECT_NEAR(glm::dot(ahead.bottom - frame.middle, frame.out),
                mechapunk::kStairsAcross - (mechapunk::kTrackOffset * kMeters), 1e-3F);
    EXPECT_NEAR(glm::dot(ahead.top - frame.middle, frame.along),
                mechapunk::kPlatformHalfLength * kMeters, 1e-3F);
    EXPECT_NEAR(glm::dot(ahead.bottom - frame.middle, frame.along),
                (mechapunk::kPlatformHalfLength * kMeters) + (1.5F * frame.middle.y), 1e-3F);
    // A rider going to or from a point on the pavement uses the nearer end.
    EXPECT_EQ(route::NearerEnd(city, platform, ahead.bottom), 1.0F);
    EXPECT_EQ(route::NearerEnd(city, platform, behind.bottom), -1.0F);
}

TEST(RouteWalks, ARobotWaitsInsideThePlatformClearOfItsEdge) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.guideway.platforms.empty());
    const std::uint32_t platform = 0;
    const auto frame = route::PlatformFrameOf(city, platform);
    const auto spot = route::PlatformSpot(sim::EntityId{41}, city, platform);
    const auto along = glm::dot(spot - frame.middle, frame.along) / kMeters;
    const auto across = glm::dot(spot - frame.middle, frame.out) / kMeters;
    EXPECT_LE(std::abs(along), mechapunk::kPlatformHalfLength) << along;
    // Between the track and the platform's outer edge, but clear of both.
    EXPECT_GE(across, mechapunk::kPlatformInner - mechapunk::kTrackOffset) << across;
    EXPECT_LE(across, mechapunk::kPlatformOuter - mechapunk::kTrackOffset) << across;
    // Two robots spread out instead of standing in one another.
    EXPECT_NE(route::PlatformSpot(sim::EntityId{42}, city, platform), spot);
}

TEST(RouteWalks, ABoardingRobotStandsInItsCarAndStepsInByTheNearestDoor) {
    const glm::vec3 middle{1.0F, 2.0F, 3.0F};
    const mechapunk::CarPose car{
        .position = middle, .forward = glm::vec3{0.0F, 0.0F, 1.0F}};
    const auto right = mechapunk::RightOf(car.forward);
    const sim::EntityId robot{41};
    const auto place = route::PlaceAboard(robot, car);
    // Aboard: on the car's floor, within 4.5 m of its middle and 0.7 m to a
    // side of the car's centre line.
    EXPECT_NEAR((place.y - middle.y) / kMeters, mechapunk::kCarFloorMeters, 1e-4F);
    EXPECT_LE(std::abs(glm::dot(place - middle, car.forward) / kMeters),
              route::kAboardAlongMeters);
    EXPECT_NEAR(std::abs(glm::dot(place - middle, right) / kMeters),
                route::kAboardSideMeters, 1e-4F);
    // The rider comes from the platform side of the car; its door pair stands
    // outside the car's wall and inside at the car's floor.
    const auto [outside, inside] = route::DoorFor(car, middle + (right * (3.0F * kMeters)));
    EXPECT_NEAR(glm::dot(outside - middle, right) / kMeters, mechapunk::kDoorOutsideMeters, 1e-4F);
    EXPECT_NEAR(glm::dot(inside - middle, right) / kMeters, mechapunk::kDoorInsideMeters, 1e-4F);
    EXPECT_NEAR(outside.y, middle.y, 1e-4F);
    EXPECT_NEAR((inside.y - middle.y) / kMeters, mechapunk::kCarFloorMeters, 1e-4F);
    // A point on the other side of the car uses that side's doors.
    const auto [otherOutside, otherInside] = route::DoorFor(car, middle - (right * (3.0F * kMeters)));
    EXPECT_NEAR(glm::dot(otherOutside - middle, right) / kMeters,
                -mechapunk::kDoorOutsideMeters, 1e-4F);
    EXPECT_NEAR(glm::dot(otherInside - middle, right) / kMeters,
                -mechapunk::kDoorInsideMeters, 1e-4F);
}

TEST(RouteWalks, ABoardingRobotRidesOneCarOfItsTrain) {
    const mechapunk::TrainPose train{
        .position = glm::vec3{0.0F},
        .forward = glm::vec3{1.0F, 0.0F, 0.0F},
        .cars = {mechapunk::CarPose{.position = glm::vec3{-1.0F, 0.0F, 0.0F},
                                              .forward = glm::vec3{1.0F, 0.0F, 0.0F}},
                 mechapunk::CarPose{.position = glm::vec3{1.0F, 0.0F, 0.0F},
                                              .forward = glm::vec3{1.0F, 0.0F, 0.0F}}}};
    // Until a route books which car to ride, robots spread over the two by the
    // hash of their ids: the same robot's place and its door are in one car,
    // and not every robot crowds into it.
    EXPECT_TRUE(&route::RiderCar(sim::EntityId{41}, train) == &train.cars[0] ||
                &route::RiderCar(sim::EntityId{41}, train) == &train.cars[1]);
    EXPECT_NE(&route::RiderCar(sim::EntityId{1}, train), &route::RiderCar(sim::EntityId{2}, train));
}

// A Street step names two nodes; the view walks the intersections between them
// (`CityView::NodesBetween` caches the city's street planner's path per pair of
// nodes, task O, step O3c2b). The way has to run over whole blocks, or a robot
// following its steps would jump a street it never crossed.
TEST(RouteWalks, AStreetLegWalksOverWholeBlocks) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.stations.empty());
    std::unordered_set<std::uint64_t> blocks;
    const auto key = [](sim::NodeId from, sim::NodeId to) {
        return (static_cast<std::uint64_t>(from.value) << 32U) | to.value;
    };
    for (const sim::CityEdge& edge : city.edges) {
        blocks.insert(key(edge.from, edge.to));
        blocks.insert(key(edge.to, edge.from));
    }
    sim::RoutePlanner routes(city);
    const sim::NodeId to = city.stations.front().node;
    for (std::size_t index = 0; index < 5 && index < city.buildings.size(); ++index) {
        const sim::NodeId from = city.buildings[index].entrance;
        const std::vector<sim::NodeId> nodes = routes.Path(from, to);
        ASSERT_FALSE(nodes.empty()) << "no street way to the station";
        EXPECT_EQ(nodes.front(), from);
        EXPECT_EQ(nodes.back(), to);
        for (std::size_t step = 1; step < nodes.size(); ++step) {
            EXPECT_NE(nodes[step], nodes[step - 1]);
            EXPECT_TRUE(blocks.contains(key(nodes[step - 1], nodes[step])))
                << nodes[step - 1].value << " to " << nodes[step].value;
        }
    }
}
