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
// REQ-212
void CityView::SubmitStationRoofs(RenderQueue& queue) const {
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size(); ++platform) {
        const PlatformFrame frame = PlatformFrameOf(platform);
        if (frame.middle.y < 0.0F) {
            continue;  // Below the street: no roof. REQ-315
        }
        for (const MetroBox& box : StationRoofPieces(frame).boxes) {
            const Transform transform{.position = {(box.minimum.x + box.maximum.x) * 0.5F, box.minimum.y,
                                                   (box.minimum.z + box.maximum.z) * 0.5F},
                                      .rotationDegrees = vec3(0.0F),
                                      .scale = box.maximum - box.minimum};
            const auto material = assets_.palette->Get(box.color, box.finish);
            if (box.opacity < 1.0F) {
                queue.SubmitTransparentMesh(*assets_.cube, transform, material, box.opacity);
            } else {
                queue.SubmitOpaqueMesh(*assets_.cube, transform, material);
            }
        }
    }
}

}  // namespace mechapunk
