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
LineFrame CityView::FrameOf(std::uint32_t line) const {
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

PlatformFrame CityView::PlatformFrameOf(std::uint32_t platform) const {
    // The guideway's own geometry (RouteWalks.hpp): the pose of the platform's
    // segment at its centre.
    return route_detail::PlatformFrameOf(city_, platform);
}

Stairs CityView::StairsOf(std::uint32_t platform, float end) const {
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
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size(); ++platform) {
        const PlatformFrame frame = PlatformFrameOf(platform);
        AddMetro(frame.middle.y < 0.0F ? BelowPlatformPieces(frame) : StationPieces(frame));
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
    underground_ = UndergroundOf(city_);
    DrawGround();
    LightPlatformsBelow();
    BatchApart(kMetroBatch, [this] {
        AddGuideway();
        AddMetro(UndergroundPieces(city_));
        AddStations();
        AddIntercityTrack();
    });
    tracks_.Batch();
}

void CityView::AddRailsBetween(vec3 from, vec3 to) {
    MetroPieces pieces;
    LayRails(pieces, from, to);
    AddMetro(pieces);
}

// REQ-261
void CityView::AddMetro(const MetroPieces& pieces) {
    for (const MetroBox& box : pieces.boxes) {
        AddStaticBox(box.minimum, box.maximum, box.color, box.glows);
    }
    for (const MetroBeam& beam : pieces.beams) {
        AddStaticBeam(beam.from, beam.to, beam.width, beam.height, beam.color);
    }
    for (const InfraItem& item : pieces.infra) {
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
