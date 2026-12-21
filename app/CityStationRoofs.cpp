// The glass roofs over the metro platforms' canopies (task AF1): one
// semi-transparent panel per platform, lying on the canopy's open frame, so
// the riders under it still show from above while the rain runs off the
// glass. Drawn every frame over the metro's static batches: a panel is a
// transparent box, and the static batches draw opaque only.

#include "CityView.hpp"

#include <algorithm>
#include <cstdint>

#include "CityMetroInternal.hpp"

namespace mechapunk {
namespace {

// The canopy frame's own shape (assets/forma/metro_canopy.forma), in meters
// from the platform's track edge on its floor: the fascia at 0.17, the
// gutter at 3.31, the purlins' tops at 3.53, the frame's ends at +-12.15.
// The glass lies just over the frame and covers all of it.
// REQ-210
constexpr float kRoofFrom = 0.17F;
constexpr float kRoofTo = 3.31F;
constexpr float kRoofBottom = 3.55F;
constexpr float kRoofThickness = 0.05F;
constexpr float kRoofHalfLength = 12.15F;

// A pale blue-grey glass, brighter and denser than the trains' window tint
// (TrainLook.cpp) at the interior panes' opacity (CityInteriors.cpp): the
// palette makes every colour linear, and that dark tint vanished over the
// dark canopy at night - the roof has to read as glass from above.
constexpr vec3 kRoofGlass{0.58F, 0.68F, 0.75F};
// REQ-211
constexpr float kRoofOpacity = 0.5F;
// The frame round the glass: a curb along its four edges, in the canopy's
// own colour, so the panel reads as a roof from every angle.
constexpr float kFrameWidth = 0.12F;
constexpr float kFrameBottom = 3.5F;
constexpr float kFrameTop = 3.64F;

}  // namespace

// REQ-212
void CityView::SubmitStationRoofs(RenderQueue& queue) const {
    const auto material = assets_.palette->Get(kRoofGlass, Finish::Gloss);
    const auto frameMaterial = assets_.palette->Get(kCanopy, Finish::Matte);
    // Across from the track's middle to the platform's track edge, where the
    // canopy stands on it (AddStations, CityMetro.cpp).
    const float inner = kPlatformInner - kTrackOffset;
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size();
         ++platform) {
        const PlatformFrame frame = PlatformFrameOf(platform);
        const vec3 ground{frame.middle.x, 0.0F, frame.middle.z};
        const vec3 edge = vec3{ground.x, frame.middle.y, ground.z} +
                          (frame.out * (inner * kS));
        // The panel over the frame's whole width and length. The platform
        // stands on straight track along a street, so the box stays upright
        // to the axes, as AddStations' boxes do.
        const vec3 a = edge + (frame.out * (kRoofFrom * kS)) -
                       (frame.along * (kRoofHalfLength * kS));
        const vec3 b = edge + (frame.out * (kRoofTo * kS)) +
                       (frame.along * (kRoofHalfLength * kS));
        const vec3 minimum{std::min(a.x, b.x), frame.middle.y + (kRoofBottom * kS),
                           std::min(a.z, b.z)};
        const vec3 maximum{std::max(a.x, b.x),
                           frame.middle.y + ((kRoofBottom + kRoofThickness) * kS),
                           std::max(a.z, b.z)};
        const Transform transform{
            .position = {(minimum.x + maximum.x) * 0.5F, minimum.y,
                         (minimum.z + maximum.z) * 0.5F},
            .rotationDegrees = vec3(0.0F),
            .scale = maximum - minimum};
        queue.SubmitTransparentMesh(*assets_.cube, transform, material, kRoofOpacity);
        // The frame round the glass: a curb along its four edges, standing a
        // little over the glass on both sides, so the panel reads as a roof
        // from every angle - the glass alone, a thin dark tint over the dark
        // canopy, disappears against it.
        const float fw = kFrameWidth * kS;
        const float fy0 = frame.middle.y + (kFrameBottom * kS);
        const float fy1 = frame.middle.y + (kFrameTop * kS);
        const auto frameBox = [&](float x0, float x1, float z0, float z1) {
            queue.SubmitOpaqueMesh(
                *assets_.cube,
                Transform{.position = {(x0 + x1) * 0.5F, fy0, (z0 + z1) * 0.5F},
                          .rotationDegrees = vec3(0.0F),
                          .scale = {x1 - x0, fy1 - fy0, z1 - z0}},
                frameMaterial);
        };
        const float x0 = minimum.x - fw, x1 = maximum.x + fw;
        const float z0 = minimum.z - fw, z1 = maximum.z + fw;
        frameBox(x0, x1, z0, minimum.z);
        frameBox(x0, x1, maximum.z, z1);
        frameBox(x0, minimum.x, minimum.z, maximum.z);
        frameBox(maximum.x, x1, minimum.z, maximum.z);
    }
}

}  // namespace mechapunk
