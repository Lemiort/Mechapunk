// REQ-315
// The ground as the view draws it, with its openings: ramps and stairs of the
// metro below the centre, and the station there while somebody looks into it.

#include "CityView.hpp"

#include <algorithm>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>

#include "CityViewInternal.hpp"

namespace mechapunk {

// One ground plane, under the whole city as it is now, in pieces round what is
// open. A second plane under a grown city would lie in the same plane as the
// first and fight it for depth. The streets that may be dug up lie with it.
void CityView::DrawGround() {
    BatchApart(kGroundBatch, [this] {
        std::vector<GroundRect> holes = underground_.cuts;
        if (belowOpen_) {
            holes.insert(holes.end(), underground_.station.begin(), underground_.station.end());
        }
        // 120 m past the outermost streets, under the metro depots too: one
        // beyond the city's edge stands up to 102 m past a line's first station
        // (CityDepots.cpp).
        const float half = (extent_ / kS * 0.5F) + kGroundBeyondMeters;
        const vec3 middle = center_ / kS;
        for (const GroundRect& part : Without({middle.x - half, middle.z - half, middle.x + half, middle.z + half}, holes)) {
            statics_.push_back({.mesh = assets_.plane.get(),
                                .transform = {.position = vec3{part.x0 + part.x1, 0.0F, part.z0 + part.z1} * (0.5F * kS),
                                              .rotationDegrees = vec3(0.0F),
                                              .scale = {(part.x1 - part.x0) * kS, 1.0F, (part.z1 - part.z0) * kS}},
                                .material = assets_.land});
        }
        for (const sim::CityEdge& edge : city_.edges) {
            if (!MayBeDug(city_, edge)) {
                continue;
            }
            const vec3 a = NodePosition(edge.from) / kS;
            const vec3 b = NodePosition(edge.to) / kS;
            const float wide = kStreetWidth / kS * 0.5F;
            const bool alongX = a.z == b.z;
            const GroundRect slab{std::min(a.x, b.x) - (alongX ? 0.0F : wide), std::min(a.z, b.z) - (alongX ? wide : 0.0F),
                                  std::max(a.x, b.x) + (alongX ? 0.0F : wide), std::max(a.z, b.z) + (alongX ? wide : 0.0F)};
            for (const GroundRect& part : Without(slab, holes)) {
                statics_.push_back({.mesh = assets_.cube.get(),
                                    .transform = {.position = vec3{part.x0 + part.x1, 0.0F, part.z0 + part.z1} * (0.5F * kS),
                                                  .rotationDegrees = vec3(0.0F),
                                                  .scale = {(part.x1 - part.x0) * kS, kStreetHeight, (part.z1 - part.z0) * kS}},
                                    .material = assets_.road});
            }
        }
    });
}

// The station below the square is open while it is chosen, or while the robot or
// the train that is followed is down there.
void CityView::LookBelow(const Selection& selection, double renderTick) {
    const bool chosen = city_.centre && selection.station < city_.stations.size() &&
                        city_.stations[selection.station].node == city_.centre->interchange;
    const std::optional<vec3> train =
        followedTrain ? TrainPosition((*followedTrain)[0], (*followedTrain)[1], renderTick) : std::nullopt;
    const bool trainBelow = train && train->y < -1.0F * kS;
    const bool open = !underground_.station.empty() && (chosen || trainBelow || (selection.robot.IsValid() && followedBelow_));
    followedBelow_ = false;  // Until the robot is placed again.
    if (open != belowOpen_) {
        belowOpen_ = open;
        DrawGround();
    }
}

// Lamps over the platforms below ground, which burn with the street lamps. The
// scene knows a street lamp by its place in the list, so those that hang there
// already stay.
void CityView::LightPlatformsBelow() {
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size(); ++platform) {
        const PlatformFrame frame = PlatformFrameOf(platform);
        if (frame.middle.y >= 0.0F) {
            continue;
        }
        for (const float along : {-8.0F, 8.0F}) {
            const vec3 bulb = frame.middle + (frame.along * (along * kS)) + (frame.out * (2.0F * kS)) + vec3{0.0F, 3.6F * kS, 0.0F};
            if (std::ranges::any_of(streetLamps_, [&](const HungLamp& lamp) { return glm::distance(lamp.bulb, bulb) < 0.5F * kS; })) {
                continue;
            }
            const vec3 floor = bulb - vec3{0.0F, 3.6F * kS, 0.0F} - (frame.out * (1.0F * kS));
            streetLamps_.push_back({.bulb = bulb, .above = 5.0F * kS, .aim = floor, .color = {1.1F, 1.0F, 0.85F}, .cutoff = 68.0F});
        }
    }
}

// Glass where the street was, so that those who walk over it do not float.
void CityView::SubmitGroundGlass(RenderQueue& queue) const {
    if (!belowOpen_) {
        return;
    }
    for (const GroundRect& part : underground_.station) {
        queue.SubmitTransparentMesh(*assets_.cube,
                                    {.position = vec3{part.x0 + part.x1, 0.0F, part.z0 + part.z1} * (0.5F * kS),
                                     .rotationDegrees = vec3(0.0F),
                                     .scale = {(part.x1 - part.x0) * kS, kStreetHeight, (part.z1 - part.z0) * kS}},
                                    assets_.palette->Get(vec3{0.45F, 0.7F, 0.8F}, Finish::Gloss), 0.12F);
    }
}

}  // namespace mechapunk
