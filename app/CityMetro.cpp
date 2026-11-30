// The elevated metro as drawn: lines, stations, stairs, platforms, trains,
// doors and the routes riders take to stations.

#include "CityView.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "CityMetroInternal.hpp"
#include "Sockets.hpp"

namespace mechapunk {
namespace {

// Doors: a leaf each side of a car's middle on each side, 1.3 m wide, on the
// outside of the car's walls; each slides 1.25 m back over the wall to open.
constexpr float kDoorLeafMeters = 1.3F;

constexpr float kDoorPlaneMeters = 1.43F;

constexpr float kDoorSlideMeters = 1.25F;

// A car's end from its middle, where the lamps sit.
constexpr float kCarEndMeters = 6.52F;

// Rider places: up to 4.5 m either way of a car's middle, 0.7 m either side.
constexpr float kAboardAlongMeters = 4.5F;

constexpr float kAboardSideMeters = 0.7F;

}  // namespace

// namespace

// A straight line's frame from its axis: only the depots use it now (stations,
// riders and trains go by the guideway), until step N8 lays depot track.
CityView::LineFrame CityView::FrameOf(std::uint32_t line) const {
    const sim::MetroLine& metro = metro_.Lines().at(line);
    const sim::CityNode& first = city_.nodes.at(city_.stations.at(metro.stations.front()).node.value);
    return {.origin = NodePosition(first.id) + vec3{0.0F, DeckHeight(metro.axis), 0.0F},
            .along = AlongOf(metro.axis),
            .across = AcrossOf(metro.axis),
            // Meters back from the first station to the grid's west or north edge,
            // where the depot stands beyond: a generated grid starts at 0, a town's
            // rings of streets reach below it.
            .edge = -(static_cast<float>(metro.axis == sim::LineAxis::Row ? first.x : first.z) -
                      ((metro.axis == sim::LineAxis::Row ? minimum_.x : minimum_.z) / kS))};
}

CityView::PlatformFrame CityView::PlatformFrameOf(std::uint32_t platform) const {
    const sim::Platform& saved = city_.guideway.platforms.at(platform);
    const sim::TrackPose pose = sim::PoseAt(city_.guideway, {.segment = saved.segment, .forward = true},
                                            static_cast<double>(saved.centerMm));
    vec3 along{static_cast<float>(pose.dx), 0.0F, static_cast<float>(pose.dz)};
    along = glm::length(along) > 0.0F ? glm::normalize(along) : vec3{1.0F, 0.0F, 0.0F};
    return {.middle = vec3{static_cast<float>(pose.x), static_cast<float>(pose.y), static_cast<float>(pose.z)} * kS,
            .along = along,
            .out = RightOf(along) * static_cast<float>(saved.side)};
}

CityView::Stairs CityView::StairsOf(std::uint32_t platform, float end) const {
    // Along the pavement past the platform's end, a step of 1.5 m for each
    // meter they climb.
    const PlatformFrame frame = PlatformFrameOf(platform);
    const float height = frame.middle.y;
    const vec3 base = vec3{frame.middle.x, 0.0F, frame.middle.z} +
                      (frame.out * (kStairsAcross - (kTrackOffset * kS)));
    const vec3 top = base + (frame.along * (end * kPlatformHalfLength * kS)) + vec3{0.0F, height, 0.0F};
    return {.top = top,
            .bottom = base + (frame.along * (end * ((kPlatformHalfLength * kS) + (1.5F * height)))) +
                      vec3{0.0F, kStreetHeight, 0.0F}};
}

float CityView::NearerEnd(std::uint32_t platform, vec3 point) const {
    return glm::distance(StairsOf(platform, -1.0F).bottom, point) <
                   glm::distance(StairsOf(platform, 1.0F).bottom, point)
               ? -1.0F
               : 1.0F;
}

vec3 CityView::PlatformSpot(sim::EntityId robot, std::uint32_t platform) const {
    // Somewhere along the platform under its canopy, clear of the edge.
    const PlatformFrame frame = PlatformFrameOf(platform);
    const std::uint64_t hash = robot.value * 2654435761ULL;
    const float along = ((static_cast<float>(hash & 0xFFU) / 255.0F) * 2.0F - 1.0F) * 11.0F;
    const float across = kPlatformInner + 0.6F +
                         ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) *
                          (kPlatformOuter - kPlatformInner - 1.0F)) -
                         kTrackOffset;
    return frame.middle + (frame.along * (along * kS)) + (frame.out * (across * kS));
}

std::uint32_t CityView::PlatformOf(const sim::Leg& leg, bool boarding) const {
    const auto& stops = city_.lines.at(leg.line).stops;
    return stops.at(boarding ? leg.fromStop : leg.toStop).platform;
}

void CityView::AddStations() {
    // One station per platform of the guideway, beside its track, with stairs
    // at both of its ends and the M sign at the foot of each (task N, N6b).
    const float deck = kDeckThickness * kS;
    // Across from the track's middle to the platform's two edges.
    const float inner = kPlatformInner - kTrackOffset;
    const float outer = kPlatformOuter - kTrackOffset;
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size(); ++platform) {
        const PlatformFrame frame = PlatformFrameOf(platform);
        const vec3 ground{frame.middle.x, 0.0F, frame.middle.z};
        const vec3 along = frame.along;
        const vec3 across = frame.out;
        const float top = frame.middle.y;
        // A box between two points along and two across; platforms stand on
        // straight track along a street, so the box stays upright to the axes.
        const auto box = [&](float alongFrom, float alongTo, float acrossFrom, float acrossTo,
                             float bottom, float height, vec3 color, bool glows = false) {
            const vec3 a = ground + (along * (alongFrom * kS)) + (across * (acrossFrom * kS));
            const vec3 b = ground + (along * (alongTo * kS)) + (across * (acrossTo * kS));
            AddStaticBox(vec3{std::min(a.x, b.x), bottom, std::min(a.z, b.z)},
                         vec3{std::max(a.x, b.x), height, std::max(a.z, b.z)}, color, glows);
        };
        const float middle = (inner + outer) * 0.5F;
        // The platform, its glowing edge, and a canopy on posts.
        box(-kPlatformHalfLength, kPlatformHalfLength, inner, outer, top - deck, top, kTrackSteel);
        box(-kPlatformHalfLength, kPlatformHalfLength, inner, inner + 0.25F, top, top + (0.03F * kS),
            kStationSign, true);
        // The canopy is an open steel frame, so the riders waiting under it
        // show from above.
        for (const float edge : {inner + 0.2F, outer}) {
            box(-12.0F, 12.0F, edge, edge + 0.2F, top + (3.3F * kS), top + (3.5F * kS), kCanopy);
        }
        for (float rib = -12.0F; rib <= 12.01F; rib += 3.0F) {
            box(rib - 0.08F, rib + 0.08F, inner + 0.2F, outer + 0.2F, top + (3.35F * kS),
                top + (3.45F * kS), kCanopy);
        }
        for (const float post : {-11.0F, 0.0F, 11.0F}) {
            box(post - 0.1F, post + 0.1F, outer - 0.3F, outer - 0.1F, top, top + (3.3F * kS), kTrackSteel);
        }
        for (const float column : {-11.0F, 11.0F}) {
            box(column - 0.45F, column + 0.45F, middle - 0.45F, middle + 0.45F, 0.0F, top - deck,
                kTrackSteel);
        }
        // Stairs down to the pavement at each end, and the M sign at their foot.
        for (const float end : {-1.0F, 1.0F}) {
            const Stairs stairs = StairsOf(platform, end);
            const vec3 run = vec3{stairs.top.x - stairs.bottom.x, 0.0F, stairs.top.z - stairs.bottom.z};
            const vec3 width = across * (0.8F * kS);
            constexpr int kSteps = 16;
            for (int step = 0; step < kSteps; ++step) {
                const float t = static_cast<float>(step + 1) / static_cast<float>(kSteps);
                const vec3 at = glm::mix(stairs.bottom, stairs.top, t);
                const vec3 a = at - width;
                const vec3 b = at + (run / static_cast<float>(kSteps)) + width;
                AddStaticBox(vec3{std::min(a.x, b.x), stairs.bottom.y, std::min(a.z, b.z)},
                             vec3{std::max(a.x, b.x), at.y, std::max(a.z, b.z)}, kTrackSteel);
            }
            const vec3 sign = stairs.bottom + (along * (end * 1.1F * kS));
            AddStaticBox(sign - vec3{0.08F * kS, 0.0F, 0.08F * kS},
                         sign + vec3{0.08F * kS, 3.0F * kS, 0.08F * kS}, kTrackSteel);
            AddStaticBox(sign + vec3{-0.28F * kS, 3.0F * kS, -0.28F * kS},
                         sign + vec3{0.28F * kS, 3.6F * kS, 0.28F * kS}, kStationSign, true);
        }
    }
}

// The metro as batches of its own (task K, step K13). A grown city redraws it
// whole: a line that gained a station is one longer deck, and a depot moves to
// the city's new edge, with nothing of the old drawing left under them.
void CityView::DrawMetro() {
    // Each line's depot first: the lines are drawn up to it, and the trains
    // leave from it.
    depots_.clear();
    const std::vector<sim::EntityId> depots = sim::LineDepots(city_, metro_);
    for (std::uint32_t line = 0; line < metro_.Lines().size(); ++line) {
        depots_.push_back(FindDepot(line, depots[line]));
    }
    BatchApart(kMetroBatch, [this] {
        AddGuideway();
        AddStations();
    });
}

void CityView::AddTrackSlab(const LineFrame& frame, float from, float to, float acrossFrom,
                            float acrossTo, float bottom, float top, vec3 color, bool glows) {
    const vec3 a = LinePoint(frame, from, acrossFrom);
    const vec3 b = LinePoint(frame, to, acrossTo);
    AddStaticBox(vec3{std::min(a.x, b.x), bottom, std::min(a.z, b.z)},
                 vec3{std::max(a.x, b.x), top, std::max(a.z, b.z)}, color, glows);
}

void CityView::AddRails(const LineFrame& frame, float from, float to, float across) {
    const float height = frame.origin.y;
    for (const float rail : {-kRailGauge, kRailGauge}) {
        AddTrackSlab(frame, from, to, across + rail - 0.08F, across + rail + 0.08F, height,
                     height + (0.2F * kS), kRail);
    }
}

void CityView::AddRailsBetween(vec3 from, vec3 to) {
    const vec3 aside = glm::normalize(glm::cross(to - from, vec3{0.0F, 1.0F, 0.0F}));
    for (const float rail : {-kRailGauge, kRailGauge}) {
        const vec3 offset = aside * (rail * kS);
        AddStaticBeam(from + offset, to + offset, 0.16F * kS, 0.2F * kS, kRail);
    }
}

void CityView::AddSwitchRails(const LineFrame& frame, float fromMeters, float fromAcross,
                              float toMeters, float toAcross) {
    AddRailsBetween(LinePoint(frame, fromMeters, fromAcross), LinePoint(frame, toMeters, toAcross));
}

void CityView::AddTrackBetween(vec3 from, vec3 to, bool rails) {
    // A little longer than the piece, so the pieces of a curve leave no gaps.
    const float deck = kDeckThickness * kS;
    const vec3 down{0.0F, deck, 0.0F};
    const vec3 overlap = glm::normalize(to - from) * (0.4F * kS);
    AddStaticBeam(from - overlap - down, to + overlap - down, 2.0F * kDeckHalf * kS * 0.9F, deck,
                  kTrackSteel);
    if (rails) {
        AddRailsBetween(from, to);
    }
}

void CityView::AddBumper(const LineFrame& frame, float meters, float across, float facing) {
    const float height = frame.origin.y;
    AddTrackSlab(frame, meters, meters + (facing * 0.5F), across - 1.2F, across + 1.2F, height,
                 height + (1.0F * kS), kBumper, true);
}

vec3 CityView::PlaceAboard(sim::EntityId robot, const TrainPose& train) const {
    const std::uint64_t hash = robot.value * 0x9E3779B97F4A7C15ULL;
    const CarPose& car = train.cars.at(hash & 1U);
    const float along = ((static_cast<float>((hash >> 8U) & 0xFFU) / 255.0F) * 2.0F - 1.0F) *
                        kAboardAlongMeters;
    const float side = ((hash >> 16U) & 1U) != 0 ? kAboardSideMeters : -kAboardSideMeters;
    return car.position + (car.forward * (along * kS)) + (RightOf(car.forward) * (side * kS)) +
           vec3{0.0F, kCarFloorMeters * kS, 0.0F};
}

std::pair<vec3, vec3> CityView::DoorFor(sim::EntityId robot, const TrainPose& train,
                                        vec3 from) const {
    const std::uint64_t hash = robot.value * 0x9E3779B97F4A7C15ULL;
    const CarPose& car = train.cars.at(hash & 1U);
    const vec3 right = RightOf(car.forward);
    const float side = glm::dot(from - car.position, right) >= 0.0F ? 1.0F : -1.0F;
    const vec3 middle = car.position;
    const vec3 floor{0.0F, kCarFloorMeters * kS, 0.0F};
    return {middle + (right * (side * kDoorOutsideMeters * kS)),
            middle + (right * (side * kDoorInsideMeters * kS)) + floor};
}

void CityView::SubmitTrains(RenderQueue& queue, double renderTick) {
    for (const sim::TrainState& state : metro_.TrainsAt(renderTick)) {
        const TrainPose train = TrainPoseOf(state);
        const bool running = state.phase == sim::TrainState::Phase::Running;
        const LineFrame frame = FrameOf(state.line);
        // The doors on the platform's side slide open while it stands there.
        const vec3 right = RightOf(train.forward);
        const float platform =
            glm::dot(frame.across * static_cast<float>(state.side), right) > 0.0F ? 1.0F : -1.0F;
        const float slide = running ? static_cast<float>(state.doors) * kDoorSlideMeters : 0.0F;
        // Each car on its own pose, so the cars follow a curve and tilt up a
        // ramp; doors and lights hang on sockets of their car (Sockets.hpp).
        for (const CarPose& car : train.cars) {
            const PropFrame body{.origin = car.position, .forward = car.forward};
            SubmitModel(queue, Prop(PropKind::TrainCar), body.origin, body.YawDegrees(), body.TiltDegrees(),
                        vec3(1.0F), kS);
            for (const float side : {-1.0F, 1.0F}) {
                const float open = side == platform ? slide : 0.0F;
                for (const float leaf : {-1.0F, 1.0F}) {
                    const float along = leaf * ((kDoorLeafMeters * 0.5F) + open);
                    // The model's +x is the car's left: a right-hand door sits at -x.
                    const PropFrame door =
                        body.Attach(Socket{.offset = {-side * kDoorPlaneMeters, 0.0F, along}}, kS);
                    SubmitModel(queue, Prop(PropKind::TrainDoor), door.origin, door.YawDegrees(),
                                door.TiltDegrees(), vec3(1.0F), kS);
                }
            }
        }
        // Headlights at the driving end and tail lights at the other, out of
        // the depot; a train reversing in a tail track changes them over.
        if (state.phase != sim::TrainState::Phase::InDepot) {
            const bool frontDrives = state.cabAhead >= 0.0;
            const float ends = frontDrives ? 1.0F : -1.0F;
            const CarPose& headCar = train.cars.at(frontDrives ? 1 : 0);
            const CarPose& tailCar = train.cars.at(frontDrives ? 0 : 1);
            const PropFrame head = PropFrame{.origin = headCar.position, .forward = headCar.forward}.Attach(
                Socket{.offset = {0.0F, 0.0F, ends * kCarEndMeters}, .facesBack = !frontDrives}, kS);
            const PropFrame tail = PropFrame{.origin = tailCar.position, .forward = tailCar.forward}.Attach(
                Socket{.offset = {0.0F, 0.0F, -ends * kCarEndMeters}, .facesBack = !frontDrives}, kS);
            SubmitModel(queue, Prop(PropKind::TrainHeadlights), head.origin, head.YawDegrees(),
                        head.TiltDegrees(), vec3(1.0F), kS);
            SubmitModel(queue, Prop(PropKind::TrainTailLights), tail.origin, tail.YawDegrees(),
                        tail.TiltDegrees(), vec3(1.0F), kS);
        }
    }
}

const std::vector<sim::Leg>& CityView::LegsOf(const RobotFrame& robot) {
    RideLegs& ride = rideLegs_[robot.id.value];
    if (!ride.known || ride.boardsAt != robot.boardsAt || ride.from != robot.rideFrom ||
        ride.to != robot.rideTo) {
        // The same trains the simulation planned the ride on.
        ride = {.known = true,
                .boardsAt = robot.boardsAt,
                .from = robot.rideFrom,
                .to = robot.rideTo,
                .legs = robot.rideFrom < city_.stations.size() && robot.rideTo < city_.stations.size()
                            ? metro_.Route(robot.rideFrom, robot.rideTo,
                                           static_cast<double>(robot.boardsAt))
                            : std::vector<sim::Leg>{}};
    }
    return ride.legs;
}

const std::vector<vec3>& CityView::StationRoute(sim::EntityId building,
                                                std::uint32_t station) {
    const auto key = std::make_pair(building.value, station);
    if (const auto cached = stationRoutes_.find(key); cached != stationRoutes_.end()) {
        return cached->second;
    }
    std::vector<vec3> points;
    const sim::Building* found = city_.FindBuilding(building);
    if (found != nullptr && station < city_.stations.size()) {
        for (const sim::NodeId node :
             routes_.Path(found->entrance, city_.stations[station].node)) {
            points.push_back(NodePosition(node));
        }
    }
    return stationRoutes_.emplace(key, std::move(points)).first->second;
}

vec3 CityView::StationPosition(std::uint32_t station) const {
    vec3 sum{0.0F};
    float count = 0.0F;
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size(); ++platform) {
        if (city_.guideway.platforms[platform].station == station) {
            sum += PlatformFrameOf(platform).middle;
            count += 1.0F;
        }
    }
    if (count > 0.0F) {
        return sum / count;
    }
    return station < city_.stations.size() ? NodePosition(city_.stations[station].node) : vec3{0.0F};
}

}  // namespace mechapunk
