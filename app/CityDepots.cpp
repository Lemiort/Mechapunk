// The metro's depots. A line whose first station has a depot building (a
// building there whose rooms are all crew rooms) keeps its trains in a shed on
// that building's roof, at the line's deck height: its sidings run across the
// line, and a curve off the up track turns into it, toward the line's start or
// its end as the building stands. A line without one keeps the old shed beyond
// the city's edge. A town's depot stands at the intersection on the line's
// street nearest its first station that had a free corner: maybe a later
// station, maybe beyond either end, where the up track runs on to it. Its
// trains run along the up track between it and the first platform. Also the
// way a train takes between its siding and that platform.

#include "CityView.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>
#include <glm/geometric.hpp>

#include "CityMetroInternal.hpp"

namespace mechapunk {
std::optional<DepotPlace> CityView::FindDepot(std::uint32_t line,
                                                  sim::EntityId depot) const {
    const sim::Building* building = depot.IsValid() ? city_.FindBuilding(depot) : nullptr;
    if (building == nullptr) {
        return std::nullopt;
    }
    const sim::MetroLine& metro = metro_.Lines().at(line);
    const LineFrame frame = FrameOf(line);
    const vec3 ground{frame.origin.x, 0.0F, frame.origin.z};
    // A depot stands on its lot, drawn from the shape the building is drawn
    // from (task X, step X6b3). Every building has a frontage (task X, step
    // X7c3), so its shape is always there to draw from.
    // REQ-168
    const BuildingShape& shape = shapes_.at(building->id.value);
    const vec3 plot = shape.center;
    // How far along the line its intersection is, on the line's street, and
    // the plot from there.
    const float corner = glm::dot((NodePosition(building->entrance) - ground) / kS, frame.along);
    const vec3 offset = (plot - NodePosition(building->entrance)) / kS;
    const float along = corner + glm::dot(offset, frame.along);
    DepotPlace found{.building = building->id.value,
                .alongSign = along < corner ? -1.0F : 1.0F,
                .acrossSign = glm::dot(offset, frame.across) < 0.0F ? -1.0F : 1.0F};
    {
        // The lead track at the building's end away from the station, the
        // sidings from there back toward it, squeezed when there are many.
        // A frontage lot's width runs along its street, and a depot's
        // frontage stands on a street along the line (DepotFrontageAt), so
        // the half along the line is the lot's width half, lotWidth / 2,
        // read off the shape's facing.
        const float half =
            (metro.axis == sim::LineAxis::Row ? ShapeHalfExtentsXZ(shape).x
                                              : ShapeHalfExtentsXZ(shape).y) /
            kS;
        found.lead = along + (found.alongSign * (half - kSidingInset));
        const std::uint32_t trains = std::max(metro.trains, 1U);
        const float spacing =
            trains > 1 ? std::min(kSidingSpacing, 2.0F * (half - kSidingInset) /
                                                      static_cast<float>(trains - 1))
                       : 0.0F;
        for (std::uint32_t train = 0; train < trains; ++train) {
            found.sidings.push_back(found.lead -
                                    (found.alongSign * spacing * static_cast<float>(train)));
        }
    }
    return found;
}

bool CityView::DepotsMoved() const {
    const std::vector<sim::EntityId> depots = sim::LineDepots(city_, metro_);
    if (depots_.size() != depots.size()) {
        return true;
    }
    for (std::size_t line = 0; line < depots.size(); ++line) {
        if (depots[line].value != (depots_[line] ? depots_[line]->building : 0)) {
            return true;
        }
    }
    return false;
}

std::vector<vec3> CityView::DepotWay(std::uint32_t line, std::uint32_t train) const {
    const LineFrame frame = FrameOf(line);
    const vec3 platform = LinePoint(frame, 0.0F, -kTrackOffset);
    if (line >= depots_.size() || !depots_[line]) {
        // Out of the siding, through its switch onto the up track.
        const float start = EdgeDepotStart(frame.edge);
        const float siding = SidingOffset(metro_.Lines().at(line), train);
        return {LinePoint(frame, start - (kEdgeLength * 0.5F), siding),
                LinePoint(frame, start, siding),
                LinePoint(frame, start + kEdgeThroat, -kTrackOffset), platform};
    }
    // Out of the shed and the throat, along the lead track, round the curve
    // onto the up track, and along it to the platform: back toward the start
    // when the depot stands past the station.
    const DepotPlace& depot = *depots_[line];
    const float siding = depot.sidings.at(std::min<std::size_t>(train, depot.sidings.size() - 1));
    const float out = depot.acrossSign;
    std::vector<vec3> way{LinePoint(frame, siding, out * (kSidingsFrom + kSidingsTo) * 0.5F),
                          LinePoint(frame, siding, out * kSidingsFrom),
                          LinePoint(frame, depot.lead, out * kThroatFrom)};
    for (int step = kCurveSteps; step >= 0; --step) {
        way.push_back(DepotCurvePoint(frame, depot,
                                      static_cast<float>(step) / static_cast<float>(kCurveSteps)));
    }
    way.push_back(platform);
    return way;
}

std::optional<std::pair<LineFrame, DepotPlace>> CityView::LaidDepot(std::uint32_t line) const {
    if (line >= city_.lines.size() || city_.lines[line].fromDepot.empty() || line >= depots_.size() ||
        !depots_[line]) {
        return std::nullopt;
    }
    const sim::Guideway& guideway = city_.guideway;
    const auto at = [&](std::uint32_t node) {
        const sim::TrackPoint& point = guideway.nodes.at(node);
        return vec3{static_cast<float>(point.x), static_cast<float>(point.y), static_cast<float>(point.z)} *
               (kS / 1000.0F);
    };
    const auto flat = [](vec3 v) { return vec3{v.x, 0.0F, v.z}; };
    const auto& ways = city_.lines[line].fromDepot;
    const sim::TrackSegment& siding = guideway.segments.at(ways.front().at(0).segment);
    const sim::TrackSegment& lead = guideway.segments.at(ways.front().at(2).segment);
    const sim::TrackSegment& curve = guideway.segments.at(ways.front().at(3).segment);
    const vec3 across = glm::normalize(flat(at(siding.from.node) - at(siding.to.node)));
    vec3 along = flat(at(lead.to.node) - at(curve.to.node));
    along = glm::normalize(along - (across * glm::dot(along, across)));
    const vec3 throat = at(lead.from.node);
    LineFrame frame{.origin = throat - (across * (kThroatFrom * kS)), .along = along, .across = across};
    DepotPlace depot{.building = depots_[line]->building, .alongSign = 1.0F, .acrossSign = 1.0F, .lead = 0.0F};
    for (const auto& way : ways) {
        const vec3 end = at(guideway.segments.at(way.at(0).segment).from.node);
        depot.sidings.push_back(glm::dot(end - frame.origin, along) / kS);
    }
    return std::pair{frame, depot};
}

void CityView::AddDepot(std::uint32_t index, const LineFrame& lineFrame) {
    // Track the simulation laid (task N, step N8b) is drawn with the rest of
    // the guideway; only the deck under the throat and the shed are left here,
    // where that track leads.
    const auto fromTrack = LaidDepot(index);
    const bool laid = fromTrack.has_value();
    const LineFrame frame = laid ? fromTrack->first : lineFrame;
    const sim::MetroLine& line = metro_.Lines().at(index);
    if (!depots_.at(index)) {
        AddMetro(EdgeDepotPieces(frame, line.trains));
        return;
    }
    AddMetro(RoofDepotPieces(frame, laid ? fromTrack->second : *depots_[index],
                             static_cast<float>(line.meters.back()), laid));
}

}  // namespace mechapunk
