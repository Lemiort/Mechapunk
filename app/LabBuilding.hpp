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
#include "MeshBatch.hpp"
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

// `unitsPerMeter` turns the pieces' meters into the world's units.
[[nodiscard]] LabBuild BuildLabBuilding(const KitParams& params, std::span<const KitPiece> pieces,
                                        const LabLook& look, ModelCache& models, RenderAssets& assets,
                                        float unitsPerMeter);

// The same lot as a site with `floors` standing, as the city draws one.
[[nodiscard]] LabBuild BuildLabSite(std::uint32_t floors, const KitParams& params, RenderAssets& assets,
                                    float unitsPerMeter);

}  // namespace mechapunk
