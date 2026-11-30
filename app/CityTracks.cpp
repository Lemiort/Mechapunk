// The guideway as the view draws it (task N, step N6a): each segment of the
// saved track sampled every 2 m into a deck and two rails, columns to the
// street, a bumper where track ends, and the trains posed on it, each car on
// its own so the cars follow a curve.

#include "CityView.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/geometric.hpp>

#include "mechapunk/sim/Guideway.hpp"

#include "CityMetroInternal.hpp"

namespace mechapunk {
namespace {

// Sampling of a segment for drawing, and the spacing of its columns.
constexpr double kSampleMm = 2000.0;

constexpr double kColumnEveryMm = 20000.0;

// A column is not raised within this of another (the tracks of one line, and
// lines on two levels, share theirs).
constexpr float kColumnClearMeters = 3.0F;

// One track's deck: today's deck carried both tracks on 7.2 m.
constexpr float kTrackDeckMeters = 3.6F;

constexpr float kColumnMeters = 0.9F;

vec3 ToView(const sim::TrackPose& pose) {
    return vec3{static_cast<float>(pose.x), static_cast<float>(pose.y), static_cast<float>(pose.z)} * kS;
}

vec3 ForwardOf(const sim::TrackPose& pose) {
    const vec3 forward{static_cast<float>(pose.dx), static_cast<float>(pose.dy), static_cast<float>(pose.dz)};
    return glm::length(forward) > 0.0F ? glm::normalize(forward) : vec3{1.0F, 0.0F, 0.0F};
}

}  // namespace

void CityView::AddGuideway() {
    const sim::Guideway& guideway = city_.guideway;
    const float deck = kDeckThickness * kS;
    const vec3 down{0.0F, deck, 0.0F};
    std::vector<vec3> columns;
    const auto column = [&](vec3 top) {
        for (const vec3& other : columns) {
            if (glm::distance(vec3{other.x, 0.0F, other.z}, vec3{top.x, 0.0F, top.z}) <
                kColumnClearMeters * kS) {
                return;
            }
        }
        columns.push_back(top);
        const float half = kColumnMeters * 0.5F * kS;
        AddStaticBox(vec3{top.x - half, 0.0F, top.z - half}, vec3{top.x + half, top.y - deck, top.z + half},
                     kTrackSteel);
    };
    for (std::uint32_t index = 0; index < guideway.segments.size(); ++index) {
        const sim::TrackMove move{.segment = index, .forward = true};
        const double length = static_cast<double>(guideway.segments[index].lengthMm);
        const auto pieces = static_cast<std::size_t>(std::max(1.0, std::ceil(length / kSampleMm)));
        vec3 last = ToView(sim::PoseAt(guideway, move, 0.0));
        for (std::size_t piece = 1; piece <= pieces; ++piece) {
            const vec3 next = ToView(sim::PoseAt(
                guideway, move, length * static_cast<double>(piece) / static_cast<double>(pieces)));
            // A little longer than the piece, so the pieces of a curve leave no gaps.
            const vec3 overlap = glm::normalize(next - last) * (0.2F * kS);
            AddStaticBeam(last - overlap - down, next + overlap - down, kTrackDeckMeters * kS, deck,
                          kTrackSteel);
            AddRailsBetween(last, next);
            last = next;
        }
        for (double mm = kColumnEveryMm * 0.5; mm < length; mm += kColumnEveryMm) {
            column(ToView(sim::PoseAt(guideway, move, mm)));
        }
    }
    // A bumper wherever track ends: a node with segments on one side only.
    std::vector<std::array<std::uint32_t, 2>> sides(guideway.nodes.size(), {0U, 0U});
    for (const sim::TrackSegment& segment : guideway.segments) {
        for (const sim::TrackEnd& end : {segment.from, segment.to}) {
            ++sides.at(end.node).at(end.side == sim::NodeSide::A ? 0 : 1);
        }
    }
    // Where a line's depot stands beyond one of its ends, the view lays the
    // up track on from that end to the depot's curve (CityDepots.cpp): no
    // bumper where that track carries on.
    std::vector<vec3> carriedOn;
    for (std::uint32_t index = 0; index < metro_.Lines().size() && index < depots_.size(); ++index) {
        if (!depots_[index] || (index < city_.lines.size() && !city_.lines[index].fromDepot.empty())) {
            continue;  // No depot, or depot track the guideway draws itself.
        }
        const LineFrame frame = FrameOf(index);
        const float end = TrackEndMeters();
        const float length = static_cast<float>(metro_.Lines()[index].meters.back());
        const float junction = DepotJunction(*depots_[index]);
        if (junction < -static_cast<float>(sim::kTailMeters)) {
            carriedOn.push_back(LinePoint(frame, -end, -kTrackOffset));
        }
        if (junction > length + static_cast<float>(sim::kTailMeters)) {
            carriedOn.push_back(LinePoint(frame, length + end, -kTrackOffset));
        }
    }
    for (std::size_t node = 0; node < guideway.nodes.size(); ++node) {
        if ((sides[node][0] == 0) == (sides[node][1] == 0)) {
            continue;
        }
        const sim::TrackPoint& end = guideway.nodes[node];
        const vec3 here = vec3{static_cast<float>(end.x), static_cast<float>(end.y),
                               static_cast<float>(end.z)} * (kS / 1000.0F);
        if (std::ranges::any_of(carriedOn, [&](const vec3& point) {
                return glm::distance(vec3{point.x, 0.0F, point.z}, vec3{here.x, 0.0F, here.z}) < 3.0F * kS;
            })) {
            continue;
        }
        const sim::TrackPoint& point = guideway.nodes[node];
        const vec3 at = vec3{static_cast<float>(point.x), static_cast<float>(point.y),
                             static_cast<float>(point.z)} * (kS / 1000.0F);
        const float half = 0.6F * kS;
        AddStaticBox(vec3{at.x - half, at.y, at.z - half}, vec3{at.x + half, at.y + (1.0F * kS), at.z + half},
                     kBumper, true);
    }
    for (std::uint32_t index = 0; index < metro_.Lines().size(); ++index) {
        AddDepot(index, FrameOf(index));
    }
}

vec3 CityView::TrainPose::EndPoint(double cabAhead, float meters, float unitsPerMeter) const {
    const float beyond = (meters - kCarOffsets.back()) * unitsPerMeter;
    const vec3 front = cars[1].position + (cars[1].forward * beyond);
    const vec3 back = cars[0].position - (cars[0].forward * beyond);
    return glm::mix(back, front, static_cast<float>((std::clamp(cabAhead, -1.0, 1.0) + 1.0) * 0.5));
}

CityView::CarPose CityView::CarOnCycle(const sim::TrainState& train, float offsetMeters) const {
    const sim::TrackPose pose =
        sim::PoseOnCycle(city_.guideway, city_.lines.at(train.line).cycle, train.move, train.alongMm,
                         static_cast<double>(offsetMeters) * 1000.0);
    return {.position = ToView(pose), .forward = ForwardOf(pose)};
}

CityView::TrainPose CityView::TrainPoseOf(const sim::TrainState& train) const {
    const LineFrame frame = FrameOf(train.line);
    // Both cars straight ahead of and behind the middle, off the guideway.
    const auto straight = [](TrainPose pose) {
        for (std::size_t car = 0; car < kCarOffsets.size(); ++car) {
            pose.cars.at(car) = {.position = pose.position + (pose.forward * (kCarOffsets.at(car) * kS)),
                                 .forward = pose.forward};
        }
        return pose;
    };
    if (train.phase == sim::TrainState::Phase::Running) {
        const bool laid = train.line < city_.lines.size() && !city_.lines[train.line].cycle.empty();
        if (!laid) {
            return straight({.position = LinePoint(frame, static_cast<float>(train.meters),
                                                   static_cast<float>(train.side) * kTrackOffset),
                             .forward = train.towardEnd ? frame.along : -frame.along});
        }
        const CarPose middle = CarOnCycle(train, 0.0F);
        TrainPose pose{.position = middle.position, .forward = middle.forward};
        for (std::size_t car = 0; car < kCarOffsets.size(); ++car) {
            pose.cars.at(car) = CarOnCycle(train, kCarOffsets.at(car));
        }
        return pose;
    }
    // In or out of its depot by the depot track the simulation laid: posed on
    // the train's way out of its siding, facing the way it is driven.
    if (train.onDepotWay && train.line < city_.lines.size() && !city_.lines[train.line].fromDepot.empty()) {
        const auto& ways = city_.lines[train.line].fromDepot;
        const auto& way = ways[std::min<std::size_t>(train.train, ways.size() - 1)];
        const auto at = [&](float offsetMeters) {
            const sim::TrackPose pose = sim::PoseOnCycle(city_.guideway, way, train.move, train.alongMm,
                                                         static_cast<double>(offsetMeters) * 1000.0, false);
            return CarPose{.position = ToView(pose), .forward = ForwardOf(pose)};
        };
        const float facing = train.depotBackward ? -1.0F : 1.0F;
        const CarPose middle = at(0.0F);
        TrainPose pose{.position = middle.position, .forward = middle.forward * facing};
        for (std::size_t car = 0; car < kCarOffsets.size(); ++car) {
            CarPose placed = at(kCarOffsets.at(car) * facing);
            placed.forward = placed.forward * facing;
            pose.cars.at(car) = placed;
        }
        return pose;
    }
    // Parked in its siding; or out of it to the first platform, or back the
    // same way.
    const std::vector<vec3> way = DepotWay(train.line, train.train);
    const auto heading = [&](std::size_t index) {
        const vec3 step = way[index] - way[index - 1];
        return glm::length(step) > 0.0F ? glm::normalize(step) : frame.along;
    };
    if (train.phase == sim::TrainState::Phase::InDepot) {
        return straight({.position = way.front(), .forward = heading(1)});
    }
    const bool leaving = train.phase == sim::TrainState::Phase::LeavingDepot;
    const float t = std::clamp(static_cast<float>(leaving ? train.progress : 1.0 - train.progress),
                               0.0F, 1.0F);
    float total = 0.0F;
    for (std::size_t index = 1; index < way.size(); ++index) {
        total += glm::distance(way[index - 1], way[index]);
    }
    float remaining = t * total;
    for (std::size_t index = 1; index < way.size(); ++index) {
        const float length = glm::distance(way[index - 1], way[index]);
        if (remaining <= length || index + 1 == way.size()) {
            const vec3 forward = heading(index);
            return straight({.position = glm::mix(way[index - 1], way[index],
                                                  length > 0.0F ? std::min(remaining / length, 1.0F) : 1.0F),
                             .forward = leaving ? forward : -forward});
        }
        remaining -= length;
    }
    return straight({.position = way.front(), .forward = heading(1)});
}


}  // namespace mechapunk
