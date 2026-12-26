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
#include "RouteWalks.hpp"

namespace mechapunk {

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
    // The guideway's own geometry (RouteWalks.hpp): the pose of the platform's
    // segment at its centre.
    return route_detail::PlatformFrameOf(city_, platform);
}

CityView::Stairs CityView::StairsOf(std::uint32_t platform, float end) const {
    return route_detail::StairsOf(city_, platform, end);
}

float CityView::NearerEnd(std::uint32_t platform, vec3 point) const {
    return route_detail::NearerEnd(city_, platform, point);
}

vec3 CityView::PlatformSpot(sim::EntityId robot, std::uint32_t platform) const {
    return route_detail::PlatformSpot(robot, city_, platform);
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
        // The platform, its glowing edge, and a canopy on posts. Its floor is
        // kPlatformMeters over the track's deck, level with the cars'.
        box(-kPlatformHalfLength, kPlatformHalfLength, inner, outer, top - (kPlatformMeters * kS) - deck,
            top, kConcrete);
        box(-kPlatformHalfLength, kPlatformHalfLength, inner, inner + 0.25F, top, top + (0.03F * kS),
            kStationSign, true);
        // The canopy is an open steel frame with a glass panel lying over it
        // (SubmitStationRoofs, CityStationRoofs.cpp), so the riders waiting
        // under it still show from above; lamps under it and benches by its
        // posts.
        const vec3 edge = vec3{ground.x, top, ground.z} + (across * (inner * kS));
        for (const InfraItem& item : PlatformFurniture(edge, across, kS)) {
            AddInfra(item);
        }
        for (const float column : {-11.0F, 11.0F}) {
            const vec3 under = ground + (along * (column * kS)) + (across * (middle * kS));
            for (const InfraItem& item : PierUnder(vec3{under.x, top - (kPlatformMeters * kS), under.z}, along,
                                                   kDeckThickness, kS)) {
                AddInfra(item);
            }
        }
        // Stairs down to the pavement at each end, and the M sign at their foot.
        for (const float end : {-1.0F, 1.0F}) {
            const Stairs stairs = StairsOf(platform, end);
            const vec3 run = vec3{stairs.top.x - stairs.bottom.x, 0.0F, stairs.top.z - stairs.bottom.z};
            const vec3 width = across * (0.8F * kS);
            constexpr int kSteps = 16;
            // A stringer and a handrail on posts at each side.
            for (const float side : {-0.85F, 0.85F}) {
                const vec3 aside = across * (side * kS);
                AddStaticBeam(stairs.bottom + aside - vec3{0.0F, 0.3F * kS, 0.0F}, stairs.top + aside,
                              0.08F * kS, 0.3F * kS, kTrackSteel);
                const vec3 rail{0.0F, 0.9F * kS, 0.0F};
                AddStaticBeam(stairs.bottom + aside + rail, stairs.top + aside + rail, 0.05F * kS, 0.05F * kS,
                              kRail);
                for (int post = 0; post <= kSteps; post += 4) {
                    const vec3 foot = glm::mix(stairs.bottom, stairs.top, static_cast<float>(post) / kSteps) + aside;
                    AddStaticBox(foot - vec3{0.025F * kS, 0.0F, 0.025F * kS},
                                 foot + vec3{0.025F * kS, 0.9F * kS, 0.025F * kS}, kRail);
                }
            }
            for (int step = 0; step < kSteps; ++step) {
                const float t = static_cast<float>(step + 1) / static_cast<float>(kSteps);
                const vec3 at = glm::mix(stairs.bottom, stairs.top, t);
                const vec3 a = at - width;
                const vec3 b = at + (run / static_cast<float>(kSteps)) + width;
                AddStaticBox(vec3{std::min(a.x, b.x), stairs.bottom.y, std::min(a.z, b.z)},
                             vec3{std::max(a.x, b.x), at.y, std::max(a.z, b.z)}, kTrackSteel);
            }
            const vec3 sign = stairs.bottom + (along * (end * 1.1F * kS));
            AddInfra(SignPostAt(sign, kS));
            AddStaticBox(sign + vec3{-0.28F * kS, kSignPostMeters * kS, -0.28F * kS},
                         sign + vec3{0.28F * kS, (kSignPostMeters + 0.6F) * kS, 0.28F * kS}, kStationSign, true);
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
    tracks_.Clear();
    BatchApart(kMetroBatch, [this] {
        AddGuideway();
        AddStations();
    });
    tracks_.Batch();
}

void CityView::AddTrackSlab(const LineFrame& frame, float from, float to, float acrossFrom,
                            float acrossTo, float bottom, float top, vec3 color, bool glows) {
    const vec3 a = LinePoint(frame, from, acrossFrom);
    const vec3 b = LinePoint(frame, to, acrossTo);
    AddStaticBox(vec3{std::min(a.x, b.x), bottom, std::min(a.z, b.z)},
                 vec3{std::max(a.x, b.x), top, std::max(a.z, b.z)}, color, glows);
}

void CityView::AddRails(const LineFrame& frame, float from, float to, float across) {
    AddRailsBetween(LinePoint(frame, from, across), LinePoint(frame, to, across));
}

void CityView::AddRailsBetween(vec3 from, vec3 to) {
    const vec3 aside = glm::normalize(glm::cross(to - from, vec3{0.0F, 1.0F, 0.0F}));
    for (const float rail : {-kRailGauge, kRailGauge}) {
        const vec3 offset = aside * (rail * kS);
        AddInfra(RailBetween(from + offset, to + offset, kS));
    }
}

void CityView::AddSwitchRails(const LineFrame& frame, float fromMeters, float fromAcross,
                              float toMeters, float toAcross) {
    AddRailsBetween(LinePoint(frame, fromMeters, fromAcross), LinePoint(frame, toMeters, toAcross));
}

void CityView::AddTrackBetween(vec3 from, vec3 to, bool rails) {
    // A little longer than the piece, so the pieces of a curve leave no gaps.
    const vec3 overlap = glm::normalize(to - from) * (0.4F * kS);
    AddInfra(ViaductBetween(from - overlap, to + overlap, 2.0F * kDeckHalf * 0.9F, kS));
    if (rails) {
        AddRailsBetween(from, to);
    }
}

void CityView::AddBumper(const LineFrame& frame, float meters, float across, float facing) {
    // Its plates at `meters`, its frame beyond, `facing` the way out, on a
    // metre more of deck.
    const float height = frame.origin.y;
    AddTrackSlab(frame, meters, meters + facing, across - kTrackOffset, across + kTrackOffset,
                 height - (kDeckThickness * kS), height, kConcrete);
    const vec3 at = LinePoint(frame, meters + (facing * 0.55F), across);
    for (const InfraItem& item : BufferStopAt(at, LinePoint(frame, meters - facing, across) - at, kS)) {
        AddInfra(item);
    }
}

vec3 CityView::PlaceAboard(sim::EntityId robot, const TrainPose& train) const {
    // The car of the route's step, and the place in it (RouteWalks.hpp).
    return route_detail::PlaceAboard(robot, route_detail::RiderCar(robot, train));
}

std::pair<vec3, vec3> CityView::DoorFor(sim::EntityId robot, const TrainPose& train,
                                        vec3 from) const {
    return route_detail::DoorFor(route_detail::RiderCar(robot, train), from);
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
        // The street way from the building's door to the station's node,
        // planned once per pair of nodes by `NodesBetween`.
        points = NodesBetween(found->entrance, city_.stations[station].node);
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
