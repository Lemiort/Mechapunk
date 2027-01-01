#pragma once

// The points of a robot's route that come from the guideway and from the cars
// of a train: a platform's frame, the stairs at both of its ends, where a rider
// waits on the platform, where it stands in a car and the pair of door points
// it steps through. Written as free functions over plain data - the saved city
// and its guideway, a platform index, a car's pose, the view's constants - so
// the route code (CityRoutes.cpp) and the layout tests can pick the points of
// a step without a CityView, which needs a renderer before it can exist at all.
// CityView's members stay thin wrappers over these, so the drawing of stations,
// trains and riders is unchanged by the move.
//
// The second half (step O3c2c) is the whole of the view's following of a
// route: `RouteWalksOf` cuts the steps a robot saved (Route.hpp) into the
// walk of the step under way, and CityView's FollowRoute (CityRoutes.cpp)
// only feeds it the plain data it owns: the two rooms' ways out in world
// points, the street paths it caches, and the pose of the train the robot's
// Ride step booked. A step's points start where the step before ended, so
// the joins never leave a robot a jump between its room, its stairs, its
// platform, its car and its door (rule 4).
//
// Positions are world units: kUnitsPerMeter (0.05) of a meter per unit, y up
// from the street; the saved geometry is in whole millimetres (Guideway.hpp).
// A platform's frame gives the way along its track and the way out from the
// track to the platform, which is the side its stairs stand on.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>

#include "CityViewInternal.hpp"
#include "CityMetroInternal.hpp"
#include "Interior.hpp"
#include "SimulationHost.hpp"
#include "mechapunk/sim/Boarding.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk {
namespace route_detail {

// Rider places inside a car: up to 4.5 m either way of its middle, 0.7 m either
// side of its centre line, on the car's floor.
constexpr float kAboardAlongMeters = 4.5F;

constexpr float kAboardSideMeters = 0.7F;

// A platform of the guideway: the pose of its segment at the platform's centre,
// its middle kPlatformMeters over the top of its track (on the platform's
// floor, level with a car's), the way along it and the way out from the track
// to it.
[[nodiscard]] inline PlatformFrame PlatformFrameOf(const sim::City& city,
                                                   std::uint32_t platform) {
    const sim::Platform& saved = city.guideway.platforms.at(platform);
    const sim::TrackPose pose =
        sim::PoseAt(city.guideway, {.segment = saved.segment, .forward = true},
                    static_cast<double>(saved.centerMm));
    vec3 along{static_cast<float>(pose.dx), 0.0F, static_cast<float>(pose.dz)};
    along = glm::length(along) > 0.0F ? glm::normalize(along) : vec3{1.0F, 0.0F, 0.0F};
    const vec3 middle{static_cast<float>(pose.x), static_cast<float>(pose.y),
                      static_cast<float>(pose.z)};
    return {.middle = (middle * kS) + vec3{0.0F, kPlatformMeters * kS, 0.0F},
            .along = along,
            .out = RightOf(along) * static_cast<float>(saved.side)};
}

// The stairs at one end of a platform (`end` is -1 or +1 along it).
[[nodiscard]] inline Stairs StairsOf(const sim::City& city, std::uint32_t platform,
                                      float end) {
    return StairsBeside(PlatformFrameOf(city, platform), end);
}

// The end of a platform whose stairs come down nearer a point: a rider going
// to or from the street, or changing lines at the station's corner, uses it.
[[nodiscard]] inline float NearerEnd(const sim::City& city, std::uint32_t platform,
                                     vec3 point) {
    return glm::distance(StairsOf(city, platform, -1.0F).bottom, point) <
                   glm::distance(StairsOf(city, platform, 1.0F).bottom, point)
               ? -1.0F
               : 1.0F;
}

// Where a robot waits for its train: somewhere along the platform under its
// canopy, clear of the track edge and in front of the benches, spread by the
// hash of its id.
[[nodiscard]] inline vec3 PlatformSpot(sim::EntityId robot, const sim::City& city,
                                       std::uint32_t platform) {
    const PlatformFrame frame = PlatformFrameOf(city, platform);
    const std::uint64_t hash = robot.value * 2654435761ULL;
    const float along = ((static_cast<float>(hash & 0xFFU) / 255.0F) * 2.0F - 1.0F) * 11.0F;
    const float across = kPlatformInner + 0.6F +
                         ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) * (kBenchRowMeters - 0.9F)) -
                         kTrackOffset;
    return frame.middle + (frame.along * (along * kS)) + (frame.out * (across * kS));
}

// The part of a Ride step's points walked at `renderTick`, from `first` to
// `last`, over the minutes `start` to `end`: in through the doors to its
// place while the train stands at the boarding platform (the step's first
// kDwellMinutes), at that place while the train runs, and out to the
// platform while it stands at the alighting one (the last kDwellMinutes).
// The car's points move with the train and the platforms' do not, so a leg
// between them is only walked while the train stands. `place` is the
// rider's place in the car (PlaceAboardAt); a walk without it is walked
// whole while boarding.
struct RideLeg {
    std::size_t first{};
    std::size_t last{};
    double start{};
    double end{};
};
[[nodiscard]] inline RideLeg RideLegAt(const sim::RouteStep& step, std::span<const WalkPoint> walk,
                                       vec3 place, double renderTick) {
    std::size_t at = 0;
    while (at + 1 < walk.size() && glm::distance(walk[at].position, place) > 1e-3F) {
        ++at;
    }
    const double middle = (step.starts + step.ends) * 0.5;
    const double boarded = std::min(step.starts + sim::kDwellMinutes, middle);
    const double alights = std::max(step.ends - sim::kDwellMinutes, middle);
    if (renderTick < boarded) {
        return {.first = 0, .last = at, .start = step.starts, .end = boarded};
    }
    if (renderTick >= alights && !walk.empty()) {
        return {.first = at, .last = walk.size() - 1, .start = alights, .end = step.ends};
    }
    return {.first = at, .last = at, .start = boarded, .end = alights};
}

// The car a rider rides: by the hash of its id, until step O8 books which car,
// which place and which door; one robot's place and its door are in one car.
[[nodiscard]] inline const CarPose& RiderCar(sim::EntityId robot,
                                             const TrainPose& train) {
    return train.cars.at((robot.value * 0x9E3779B97F4A7C15ULL) & 1U);
}

// Where a rider stands aboard: on the car's floor, within kAboardAlongMeters
// of its middle and kAboardSideMeters to either side, spread by its own id.
[[nodiscard]] inline vec3 PlaceAboard(sim::EntityId robot, const CarPose& car) {
    const std::uint64_t hash = robot.value * 0x9E3779B97F4A7C15ULL;
    const float along =
        ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) * 2.0F - 1.0F) * kAboardAlongMeters;
    const float side = ((hash >> 16U) & 1U) != 0 ? kAboardSideMeters : -kAboardSideMeters;
    return car.position + (car.forward * (along * kS)) +
           (RightOf(car.forward) * (side * kS)) + vec3{0.0F, kCarFloorMeters * kS, 0.0F};
}

// ---------------------------------------------------------------------------
// The booked place (task O, step O9): the simulation says which car of the
// train, which place of it and which doors, so the view stands the robot where
// the booking says rather than where a hash of its id says.

// The view's car for the simulation's car number: car 0 is the one ahead in the
// direction of travel, which `TrainPose::cars` lists last (kCarOffsets).
[[nodiscard]] inline const CarPose& BookedCar(std::uint32_t car, const TrainPose& train) {
    return train.cars.at(car == 0U ? 1U : 0U);
}

// A car's seats and standing places as the settings default them: the view reads
// no settings (a changed `metro.seatsPerCar` moves the booked places, not the
// drawn ones' spacing).
inline constexpr std::uint32_t kDrawnSeats = 16;
inline constexpr std::uint32_t kDrawnStanding = 24;

// Where place `place` of a car is: its point in the car's coordinates (along the
// train, ahead positive, and across it, right positive, in millimetres), on the
// car's floor.
[[nodiscard]] inline vec3 PlaceAboardAt(std::uint32_t place, const CarPose& car) {
    const sim::PlacePoint point = sim::PlaceOf(place, kDrawnSeats, kDrawnStanding);
    return car.position + (car.forward * (static_cast<float>(point.alongMm) * 0.001F * kS)) +
           (RightOf(car.forward) * (static_cast<float>(point.acrossMm) * 0.001F * kS)) +
           vec3{0.0F, kCarFloorMeters * kS, 0.0F};
}

// The way a rider on place `place` faces once seated (task T, step T4):
// across the car toward the aisle, its back to the wall its seat hangs on;
// nothing for a standing place.
// REQ-159
[[nodiscard]] inline std::optional<vec3> SeatedFacing(std::uint32_t place, const CarPose& car) {
    const sim::PlacePoint point = sim::PlaceOf(place, kDrawnSeats, kDrawnStanding);
    if (!point.seated) {
        return std::nullopt;
    }
    return RightOf(car.forward) * (point.acrossMm > 0 ? -1.0F : 1.0F);
}

// The outside and the inside of the car's door `door` (0 and 1 left, 2 and 3
// right, behind first): kDoorAlongMm ahead of or behind the car's middle.
[[nodiscard]] inline std::pair<vec3, vec3> DoorAt(const CarPose& car, std::uint32_t door) {
    const vec3 right = RightOf(car.forward);
    const float side = door < sim::kDoorsPerCarSide ? -1.0F : 1.0F;
    const float along = (door % 2U == 0U ? -1.0F : 1.0F) *
                        static_cast<float>(sim::kDoorAlongMm) * 0.001F * kS;
    const vec3 floor{0.0F, kCarFloorMeters * kS, 0.0F};
    const vec3 base = car.position + (car.forward * along);
    return {base + (right * (side * kDoorOutsideMeters * kS)) + floor,
            base + (right * (side * kDoorInsideMeters * kS)) + floor};
}

// The outside and the inside of the car's door on the side a point is on: the
// two steps of getting on or off, outside on the platform side of the car's
// wall and inside at its floor.
[[nodiscard]] inline std::pair<vec3, vec3> DoorFor(const CarPose& car, vec3 from) {
    const vec3 right = RightOf(car.forward);
    const float side = glm::dot(from - car.position, right) >= 0.0F ? 1.0F : -1.0F;
    const vec3 floor{0.0F, kCarFloorMeters * kS, 0.0F};
    return {car.position + (right * (side * kDoorOutsideMeters * kS)) + floor,
            car.position + (right * (side * kDoorInsideMeters * kS)) + floor};
}

// ---------------------------------------------------------------------------
// Following a robot's saved route (task O, step O3c2c). The whole of the
// view's point picking lives here as free functions over plain data, so
// `CityView::FollowRoute` (CityRoutes.cpp) only collects the plain data it
// owns - the ways out of the trip's two rooms in world points, the street
// paths it caches per pair of nodes, and the pose at this frame of the car
// the route's ride is on - and the layout tests can follow a generated
// city's steps without a renderer. A step's points begin at the point the
// step before ends at, so no boundary between two steps leaves a robot a
// jump between its room, its stairs, its platform, its car and its door
// (rule 4).

// The points of one Elevator step in world points: in front of its car's doors
// on the floor it gets in at, inside the shaft there, inside the shaft at the
// floor it gets out at, and in front of the doors there. `valid` is false for
// a building the view has no shape for.
struct ElevatorWalk {
    bool valid{false};
    WalkPoint doorFrom{};
    WalkPoint insideFrom{};
    WalkPoint insideTo{};
    WalkPoint doorTo{};
    // Round the shaft's corner to and from its doors (`LiftShaft::Aside`).
    // REQ-349
    std::optional<WalkPoint> asideFrom{};
    std::optional<WalkPoint> asideTo{};
    // The halls of the cores of both floors: a way to or from the lift leaves
    // the way to the stairs there.
    // REQ-354
    std::optional<WalkPoint> hallFrom{};
    std::optional<WalkPoint> hallTo{};
    // On the ground floor, the way round what stands between the doors and the
    // street, from the doors out (`LiftWayOut`).
    std::vector<WalkPoint> past;
};

// What one robot's trip needs, as plain data.
struct RouteWalks {
    // The way out of the room the robot left, and out of the room it is going
    // to: the `CityView::RoomWays` points built from `mechapunk::WayOut` over
    // the building's plan read - the open interior's - and `ToWorld`, each
    // beginning at the spot its robot takes in that room; a room without a
    // plan unit keeps the old plate `WayOut` until S6e. A way runs from that
    // spot out through the room's door and the floor's core, down one flight
    // a floor at a time, to the pavement in front of the lobby - so its last
    // point labelled with a floor is that floor's landing, and the ground
    // floor's is the pavement.
    std::span<const WalkPoint> outWay;
    std::span<const WalkPoint> inWay;
    // For every Street step of the route, in the route's order of its Street
    // steps: the intersections walked between the step's two nodes
    // (`CityView::NodesBetween`), beginning at the step's `fromNode`. Borrowed
    // from the view's per-node-pair cache rather than copied: a frame asks this
    // of every walking robot.
    std::span<const std::span<const glm::vec3>> streets;
    // The car of the train the route's ride the robot is on books, posed at
    // this frame; nothing while no ride of the route is under way.
    std::optional<CarPose> car{};
    // For every Elevator step of the route, in the route's order of them: the
    // points of its car's doors and of its place in the shaft, at both floors.
    std::span<const ElevatorWalk> elevators;
    // For a route that begins with Alight: from the seat in the train to the
    // hall's floor, and from there to the street (StationHall.hpp).
    // REQ-310
    std::span<const WalkPoint> alight{};
    std::span<const WalkPoint> hall{};
};

// The points of the step at `index` of `route`: the step's own points, begun
// at the point the step before ends at. Empty only for an out-of-range step.
[[nodiscard]] std::vector<WalkPoint> StepPoints(const sim::City& city,
                                                const std::vector<sim::RouteStep>& route,
                                                const RobotFrame& robot,
                                                const RouteWalks& walks,
                                                std::size_t index);

namespace {

// The last point of `way` labelled with `floor`: that floor's landing at the
// building's core, or the pavement where the way stands for the ground floor.
inline std::size_t LandingOf(const std::span<const WalkPoint>& way,
                             std::uint32_t floor) {
    std::size_t last = way.empty() ? 0U : way.size() - 1U;
    for (std::size_t point = 0U; point < way.size(); ++point) {
        if (way[point].floor == floor) {
            last = point;
        }
    }
    return last;
}

// Where a way on `floor` is left for the lift, or come back to from it: in the
// hall of the core, not at the head of the stairs.
// REQ-354
inline std::size_t LiftHallOf(const std::span<const WalkPoint>& way, std::uint32_t floor, const std::optional<WalkPoint>& hall) {
    std::size_t best = LandingOf(way, floor);
    float nearest = kS;
    for (std::size_t point = 0U; hall && point < way.size(); ++point) {
        const float apart = glm::distance(way[point].position, hall->position);
        if (way[point].floor == floor && apart < nearest) {
            nearest = apart;
            best = point;
        }
    }
    return best;
}

// Adds a point to a walk, skipping one where the walk already stands, so a
// step that begins where the one before ended adds no doubled point.
inline void PushPoint(std::vector<WalkPoint>& walk, WalkPoint point) {
    if (!walk.empty() &&
        glm::distance(walk.back().position, point.position) < 1e-3F) {
        walk.back().steps = std::max(walk.back().steps, point.steps);
        return;
    }
    walk.push_back(point);
}

// A point on the pavement: robots spread across the street there.
inline void PushNode(std::vector<WalkPoint>& walk, glm::vec3 position) {
    PushPoint(walk, {.position = position,
                     .spread = 1.0F,
                     .building = sim::EntityId{},
                     .floor = 0U});
}

// A point walked exactly: inside a building, on a platform, in a car.
inline void PushDeck(std::vector<WalkPoint>& walk, glm::vec3 position, float steps = -1.0F) {
    PushPoint(walk, {.position = position,
                     .spread = 0.0F,
                     .building = sim::EntityId{},
                     .floor = 0U,
                     .steps = steps});
}

// A platform's stairs, to the platform or from it. Over the middle of a step a
// walker is as high as the step, so at either end the first is half a tread in.
// REQ-352
inline void PushStairs(std::vector<WalkPoint>& walk, const Stairs& stairs, bool toPlatform) {
    const auto steps = static_cast<float>(stairs.steps);
    const bool above = stairs.top.y > stairs.bottom.y;
    const glm::vec3 step = (stairs.top - stairs.bottom) / steps;
    const glm::vec3 half{step.x * 0.5F, 0.0F, step.z * 0.5F};
    std::array<std::pair<glm::vec3, float>, 4> points{{
        {stairs.bottom, -1.0F},
        {stairs.bottom + half, above ? 0.0F : steps},
        {stairs.top - half - glm::vec3{0.0F, step.y, 0.0F}, above ? steps - 1.0F : 1.0F},
        {stairs.top, above ? steps : 0.0F},
    }};
    if (!toPlatform) {
        std::ranges::reverse(points);
    }
    for (const auto& [position, at] : points) {
        PushDeck(walk, position, at);
    }
}

// The points of `way` from one index to the other, both ends walked, out of
// the room or back in. An empty way - a room the view does not know - adds
// nothing.
inline void PushWay(std::vector<WalkPoint>& walk,
                    const std::span<const WalkPoint>& way, std::size_t first,
                    std::size_t second, bool reversed) {
    if (way.empty()) {
        return;
    }
    const std::size_t low = std::min(std::min(first, second), way.size() - 1U);
    const std::size_t high = std::min(std::max(first, second), way.size() - 1U);
    if (reversed) {
        for (std::size_t point = high + 1U; point-- > low;) {
            PushPoint(walk, way[point]);
        }
        return;
    }
    for (std::size_t point = low; point <= high; ++point) {
        PushPoint(walk, way[point]);
        if (point == high) {
            break;
        }
    }
}

// The platform of a ride's stop it boards at or leaves by, as the step's own
// line and stops name it.
inline std::uint32_t PlatformOf(const sim::City& city, const sim::RouteStep& ride,
                               bool boarding) {
    return city.lines.at(ride.line).stops.at(boarding ? ride.fromStop : ride.toStop).platform;
}

// The end of the boarding platform's stairs a ride's robot comes in from:
// the end the StationStairs step before it names, the one behind the
// platform's segment while nothing says otherwise.
inline float BoardingEndOf(const std::vector<sim::RouteStep>& route,
                           std::size_t index) {
    if (index == 0U || route[index - 1U].kind != sim::StepKind::StationStairs) {
        return -1.0F;
    }
    return route[index - 1U].end == 1U ? 1.0F : -1.0F;
}

// The end of the alighting platform's stairs a ride goes out by: the end the
// step after it names, the one behind the platform's segment while a transfer
// or nothing follows.
inline float AlightingEndOf(const std::vector<sim::RouteStep>& route,
                            std::size_t index) {
    const std::size_t next = index + 1U;
    if (next >= route.size() || route[next].kind != sim::StepKind::StationStairs) {
        return -1.0F;
    }
    return route[next].end == 1U ? 1.0F : -1.0F;
}

// Whether a ride's step names stops of the city as it now stands: a city that
// grew or had its guideway rebuilt under a robot's walk leaves its steps
// pointing out of range.
inline bool NamesStop(const sim::City& city, const sim::RouteStep& ride) {
    if (ride.line >= city.lines.size()) {
        return false;
    }
    const auto& stops = city.lines[ride.line].stops;
    return ride.fromStop < stops.size() && ride.toStop < stops.size();
}

// A station step's platform, too: a platform index comes from the city the
// steps were planned in.
inline bool StandsOn(const sim::City& city, std::uint32_t platform) {
    return platform < city.guideway.platforms.size();
}

// Where a robot waits for the door of the ride it is about to board to stop: on
// the platform beside the car's door, the car's middle 6.8 m from the train's, 1 m
// back from the platform's edge and spread a little by its id.
[[nodiscard]] inline vec3 PlatformSpotFor(sim::EntityId robot, const sim::City& city,
                                          const sim::RouteStep& ride) {
    const PlatformFrame frame = PlatformFrameOf(city, PlatformOf(city, ride, true));
    // The train runs along the platform's segment when its end ahead is the
    // segment's forward end, and the other way when it is not.
    const float direction = sim::AheadEndOfStop(city, ride.line, ride.fromStop) == 1U ? 1.0F : -1.0F;
    const float carSign = ride.car == 0U ? 1.0F : -1.0F;
    const float doorSign = ride.door % 2U == 0U ? -1.0F : 1.0F;
    const std::uint64_t hash = robot.value * 2654435761ULL;
    const float spreadAlong = ((static_cast<float>(hash & 0xFFU) / 255.0F) - 0.5F) * 1.2F;
    const float spreadAcross = (static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) * 0.8F;
    const float along =
        (direction * ((carSign * (-kCarOffsets[0])) +
                      (doorSign * static_cast<float>(sim::kDoorAlongMm) * 0.001F))) +
        spreadAlong;
    const float across = kPlatformInner + 1.0F + spreadAcross - kTrackOffset;
    return frame.middle + (frame.along * (along * kS)) + (frame.out * (across * kS));
}

// Out of the lift at the floor it has reached, and through the lobby to the
// pavement on the ground floor: walked once the car stands there, so at the
// start of the step after the ride.
// REQ-349
inline void LeaveLift(std::vector<WalkPoint>& walk, const sim::RouteStep& step, const RouteWalks& walks, const ElevatorWalk& car) {
    PushPoint(walk, car.doorTo);
    if (car.asideTo) {
        PushPoint(walk, *car.asideTo);
    }
    if (step.toFloor != 0U) {
        return;
    }
    PushWay(walk, car.past, 0U, car.past.size(), false);
    if (step.fromFloor > 0U && walks.outWay.size() >= 2U) {
        PushWay(walk, walks.outWay, walks.outWay.size() - 2U, walks.outWay.size() - 1U, false);
    }
}

// The walk of the route's Elevator step at `index`, or null.
inline const ElevatorWalk* LiftOf(const std::vector<sim::RouteStep>& route, const RouteWalks& walks, std::size_t index) {
    const auto ordinal = static_cast<std::size_t>(std::count_if(
        route.begin(), route.begin() + static_cast<std::ptrdiff_t>(index),
        [](const sim::RouteStep& step) { return step.kind == sim::StepKind::Elevator; }));
    return ordinal < walks.elevators.size() && walks.elevators[ordinal].valid ? &walks.elevators[ordinal] : nullptr;
}

// The step's own points, from where it begins to where it ends: which floor's
// core an indoor step reaches, which platform a station step climbs and which
// car a ride boards all come out of the step's own fields.
void OwnPoints(std::vector<WalkPoint>& walk, const sim::City& city,
               const std::vector<sim::RouteStep>& route, const RobotFrame& robot,
               const RouteWalks& walks, std::size_t index) {
    const sim::RouteStep& step = route.at(index);
    switch (step.kind) {
        case sim::StepKind::Indoors: {
            if (index == 1U && route.front().kind == sim::StepKind::Alight) {
                PushWay(walk, walks.hall, 0U, walks.hall.size(), false);
                break;
            }
            // Across one floor of a building between a room and its core:
            // out of the room the robot is in, or into the one it is going to.
            if (step.room == robot.destination) {
                // Back in: from that floor's landing down the way to its spot.
                const std::uint32_t floor =
                    index > 0U && (route[index - 1U].kind == sim::StepKind::Stairs ||
                                   route[index - 1U].kind == sim::StepKind::Elevator)
                        ? route[index - 1U].toFloor
                        : 0U;
                const ElevatorWalk* lift = floor > 0U && route[index - 1U].kind == sim::StepKind::Elevator ? LiftOf(route, walks, index - 1U) : nullptr;
                PushWay(walk, walks.inWay, lift != nullptr ? LiftHallOf(walks.inWay, floor, lift->hallTo) : LandingOf(walks.inWay, floor), 0U, true);
            } else {
                const std::uint32_t floor =
                    index + 1U < route.size() &&
                    (route[index + 1U].kind == sim::StepKind::Stairs ||
                     route[index + 1U].kind == sim::StepKind::Elevator)
                        ? route[index + 1U].fromFloor
                        : 0U;
                const ElevatorWalk* lift = floor > 0U && route[index + 1U].kind == sim::StepKind::Elevator ? LiftOf(route, walks, index + 1U) : nullptr;
                PushWay(walk, walks.outWay, 0U, lift != nullptr ? LiftHallOf(walks.outWay, floor, lift->hallFrom) : LandingOf(walks.outWay, floor), false);
            }
            break;
        }
        case sim::StepKind::Alight: {
            PushWay(walk, walks.alight, 0U, walks.alight.size(), false);
            break;
        }
        case sim::StepKind::Stairs: {
            // A flight of the building, both of its landings walked. Down runs
            // along the way out of the room the robot left, and as far as the
            // pavement when the step's other floor is the ground one; up runs
            // back up the way into the room it is going to.
            if (step.fromFloor == step.toFloor) {
                break;  // A minute the trip charged to no flight at all.
            }
            if (step.fromFloor > step.toFloor) {
                const auto& way = walks.outWay;
                PushWay(walk, way, LandingOf(way, step.fromFloor),
                        LandingOf(way, step.toFloor), false);
            } else {
                const auto& way = walks.inWay;
                PushWay(walk, way, LandingOf(way, step.fromFloor),
                        LandingOf(way, step.toFloor), true);
            }
            break;
        }
        case sim::StepKind::Street: {
            // The intersections between the step's two nodes, in the way the
            // street planner gives them: from `fromNode` to `toNode`.
            std::size_t street = 0U;
            for (std::size_t point = 0U; point < index; ++point) {
                if (route[point].kind == sim::StepKind::Street) {
                    ++street;
                }
            }
            if (street >= walks.streets.size()) {
                break;
            }
            const std::span<const glm::vec3> path = walks.streets[street];
            for (const glm::vec3& position : path) {
                // On the pavement's own height, where a station's stairs come
                // down: a robot walked along the streets neither sinks to the
                // road's level nor floats above the pavement.
                PushNode(walk, position + glm::vec3{0.0F, kStreetHeight, 0.0F});
            }
            break;
        }
        case sim::StepKind::StationStairs: {
            // The stairs at the step's end of the platform, up to the platform
            // or down from it.
            if (!StandsOn(city, step.platform)) {
                break;  // A guideway the steps were not planned in.
            }
            const Stairs stairs =
                StairsOf(city, step.platform, step.end == 1U ? 1.0F : -1.0F);
            PushStairs(walk, stairs, step.up);
            break;
        }
        case sim::StepKind::Wait: {
            // The place the robot waits on the platform for its train: beside
            // the door of the car it booked when that door stops (a route that
            // books no ride keeps the old spot along the platform).
            if (index + 1U < route.size() && route[index + 1U].kind == sim::StepKind::Ride &&
                NamesStop(city, route[index + 1U]) &&
                StandsOn(city, PlatformOf(city, route[index + 1U], true))) {
                PushDeck(walk, PlatformSpotFor(robot.id, city, route[index + 1U]));
            } else {
                PushDeck(walk, PlatformSpot(robot.id, city, step.platform));
            }
            break;
        }
        case sim::StepKind::Ride: {
            if (!walks.car.has_value() || step.line >= city.lines.size()) {
                break;  // No train booked to walk to.
            }
            const CarPose& car = *walks.car;
            // In by the doors on the side of the boarding platform - the side
            // the point the step begins at is on - to its own place in the
            // car, and out by the doors on the side of the platform it leaves
            // at, down to that platform's stairs.
            const auto [outside, inside] = DoorAt(car, step.door);
            PushDeck(walk, outside);
            PushDeck(walk, inside);
            PushDeck(walk, PlaceAboardAt(step.place, car));
            const Stairs alight =
                StairsOf(city, PlatformOf(city, step, false),
                         AlightingEndOf(route, index));
            const auto [leaveOutside, leaveInside] = DoorAt(car, step.alightDoor);
            PushDeck(walk, leaveInside);
            PushDeck(walk, leaveOutside);
            PushDeck(walk, alight.top);
            break;
        }
        case sim::StepKind::Transfer: {
            // Changing line at the station: down the stairs of the platform
            // the ride before leaves at, along to the stairs of the platform
            // the next ride boards at, and up them.
            if (index > 0U && route[index - 1U].kind == sim::StepKind::Ride) {
                const Stairs down =
                    StairsOf(city, PlatformOf(city, route[index - 1U], false),
                             AlightingEndOf(route, index - 1U));
                PushStairs(walk, down, false);
            }
            if (index + 1U < route.size() &&
                route[index + 1U].kind == sim::StepKind::Ride) {
                const Stairs up =
                    StairsOf(city, PlatformOf(city, route[index + 1U], true),
                             BoardingEndOf(route, index + 1U));
                PushStairs(walk, up, true);
            }
            break;
        }
        case sim::StepKind::Elevator: {
            // To the car's doors on the floor it gets in at, into the shaft,
            // up or down it, and out at the other floor: in from the pavement
            // through the lobby when it starts on the ground floor, and out to
            // the pavement through it when it ends there.
            const ElevatorWalk* lift = LiftOf(route, walks, index);
            if (lift == nullptr) {
                break;
            }
            const ElevatorWalk& car = *lift;
            if (step.fromFloor < step.toFloor && step.fromFloor == 0U &&
                walks.inWay.size() >= 2U) {
                PushWay(walk, walks.inWay, walks.inWay.size() - 2U,
                        walks.inWay.size() - 1U, true);
            }
            if (step.fromFloor == 0U) {
                PushWay(walk, car.past, 0U, car.past.size(), true);
            }
            if (car.asideFrom) {
                PushPoint(walk, *car.asideFrom);
            }
            PushPoint(walk, car.doorFrom);
            PushPoint(walk, car.insideFrom);
            PushPoint(walk, car.insideTo);
            if (index + 1U == route.size()) {
                LeaveLift(walk, step, walks, car);
            }
            break;
        }
        default:
            break;
    }
}

}  // namespace

// The step's own points, begun at the point the step before ends at - which
// is why walking the steps one at a time never leaves a robot a jump.
[[nodiscard]] inline std::vector<WalkPoint> StepPoints(const sim::City& city,
                                  const std::vector<sim::RouteStep>& route,
                                  const RobotFrame& robot, const RouteWalks& walks,
                                  std::size_t index) {
    std::vector<WalkPoint> walk;
    if (index >= route.size()) {
        return walk;
    }
    if (index > 0U) {
        const std::vector<WalkPoint> before = StepPoints(city, route, robot, walks, index - 1U);
        if (!before.empty()) {
            PushPoint(walk, before.back());
        }
        if (route[index - 1U].kind == sim::StepKind::Elevator) {
            if (const ElevatorWalk* lift = LiftOf(route, walks, index - 1U)) {
                LeaveLift(walk, route[index - 1U], walks, *lift);
            }
        }
    }
    OwnPoints(walk, city, route, robot, walks, index);
    return walk;
}

}  // namespace route_detail
}  // namespace mechapunk
