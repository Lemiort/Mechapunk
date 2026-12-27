#pragma once

// REQ-260
// The lab's building as the game would draw it: the pieces of the kit with
// the kit's colors, patterns and posters and the rooms behind the windows,
// cut open at a floor when asked.

#include <array>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "GameRenderer.hpp"
#include "InteriorWindows.hpp"
#include "MeshBatch.hpp"
#include "RenderQueue.hpp"
#include "ModelCache.hpp"

namespace mechapunk {

struct LabLook {
    bool cutaway{false};
    int openFloor{};
    bool wireframe{false};
    bool neonFromSeed{true};
    float litShare{0.4F};
    std::array<glm::vec3, kPieceKinds> colors{};  // Per PieceKind, as the lab edits them.
};

struct LabBuild {
    std::vector<MeshBatch> batches;  // Empty as a wireframe.
    std::vector<KitPiece> shown;     // What the cutaway left.
    glm::vec3 size{0.0F};            // The box round what stands, in meters.
};

inline constexpr float kCutHeight = 1.3F;  // Walls of the open floor are cut here.

// What stands behind the windows of a building of this style, which has no
// rooms of the city to read it from.
[[nodiscard]] WindowRoom LabRoomOf(LabStyle style);

// The tile grid round the lot (a line every meter, a stronger one every five)
// and the lot's edge in a bright line.
[[nodiscard]] std::vector<MeshBatch> LotGrid(const KitParams& params, RenderAssets& assets, float unitsPerMeter);

// Queues the ground and, along the lot's front, the pavement and the road.
void SubmitLotGround(RenderQueue& queue, const KitParams& params, RenderAssets& assets, float unitsPerMeter);

// `unitsPerMeter` turns the pieces' meters into the world's units.
[[nodiscard]] LabBuild BuildLabBuilding(const KitParams& params, std::span<const KitPiece> pieces,
                                        const LabLook& look, ModelCache& models, RenderAssets& assets,
                                        float unitsPerMeter);

// The same lot as a site with `floors` standing, as the city draws one.
[[nodiscard]] LabBuild BuildLabSite(std::uint32_t floors, const KitParams& params, RenderAssets& assets,
                                    float unitsPerMeter);

}  // namespace mechapunk
