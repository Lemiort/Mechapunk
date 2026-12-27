// REQ-260

#include "LabBuilding.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <utility>

#include <glm/common.hpp>

#include "InteriorWindowLook.hpp"
#include "InteriorWindows.hpp"
#include "KitLook.hpp"
#include "ObjectDraws.hpp"

namespace mechapunk {

namespace {

using glm::vec3;

// What stands behind the windows of a floor of this style, for a building
// that has no rooms of the city to read it from.
WindowRoom RoomOf(LabStyle style) {
    switch (style) {
        case LabStyle::Dorm: return WindowRoom::Dorm;
        case LabStyle::OfficeTower:
        case LabStyle::Skyscraper:
        case LabStyle::PoliceStation:
        case LabStyle::Hospital: return WindowRoom::Office;
        case LabStyle::Mall:
        case LabStyle::MiniMarket: return WindowRoom::Shop;
        case LabStyle::Cinema:
        case LabStyle::Theater: return WindowRoom::Leisure;
        case LabStyle::Shed:
        case LabStyle::Warehouse:
        case LabStyle::Factory: return WindowRoom::Empty;
        default: return WindowRoom::Home;
    }
}

}  // namespace

LabBuild BuildLabSite(std::uint32_t floors, const KitParams& params, RenderAssets& assets, float unitsPerMeter) {
    std::map<const Material*, std::pair<std::shared_ptr<const Material>, std::vector<Transform>>> groups;
    for (const ObjectDraw& draw : SiteDraws(floors, static_cast<std::uint32_t>(params.lotWidth),
                                            static_cast<std::uint32_t>(params.lotDepth))) {
        std::shared_ptr<const Material> material = assets.palette->Get(draw.color);
        Transform placed = draw.transform;
        placed.position *= unitsPerMeter;
        placed.scale *= unitsPerMeter;
        auto& group = groups[material.get()];
        group.first = std::move(material);
        group.second.push_back(placed);
    }
    LabBuild build;
    const DrawBounds bounds = BoundsOf(SiteDraws(floors, static_cast<std::uint32_t>(params.lotWidth),
                                                 static_cast<std::uint32_t>(params.lotDepth)), {});
    build.size = bounds.maximum - bounds.minimum;
    for (auto& [key, group] : groups) {
        build.batches.emplace_back(*assets.cube, gsl_lite::not_null{group.first}, group.second);
    }
    return build;
}

LabBuild BuildLabBuilding(const KitParams& params, std::span<const KitPiece> pieces, const LabLook& look,
                          ModelCache& models, RenderAssets& assets, float unitsPerMeter) {
    struct Group {
        const Mesh* mesh{};
        std::shared_ptr<const Material> material;
        std::vector<Transform> transforms;
    };
    std::map<std::pair<const Mesh*, const Material*>, Group> groups;
    const KitMeshes& kit = models.Kit();
    MaterialPalette& palette = *assets.palette;
    const auto open = static_cast<std::uint32_t>(look.openFloor);
    const float cut = (static_cast<float>(open) * params.floorHeight) + params.slabThickness + kCutHeight;
    LabBuild build;
    for (KitPiece piece : pieces) {
        const bool modelled = piece.ornament != Ornament::None &&
                              kit.bounds.at(static_cast<std::size_t>(piece.ornament)).has_value();
        const bool openFurniture = piece.floor == open && piece.kind == PieceKind::Furniture;
        // An ornament cannot be cut: it goes with its floor, but the open
        // floor keeps its furniture.
        if (look.cutaway && modelled && (piece.floor > open || (piece.floor == open && !openFurniture))) {
            continue;
        }
        if (look.cutaway && piece.floor >= open && !openFurniture) {
            // The open floor is cut at sill height; everything above it goes.
            if (piece.floor > open || piece.minimum.y >= cut) {
                continue;
            }
            piece.maximum.y = std::min(piece.maximum.y, cut);
        }
        build.shown.push_back(piece);
        if (look.wireframe) {
            continue;  // Only the lines are drawn.
        }
        const auto kind = static_cast<std::size_t>(piece.kind);
        for (const KitDraw& draw : LookOf(std::span{&piece, 1}, params.seed, kit, look.litShare)) {
            const Mesh* mesh = models.Of(draw);
            if (mesh == nullptr) {
                continue;
            }
            // The lab's own colors: the piece's color scaled as the panel
            // changed its kind's.
            vec3 color = draw.color;
            vec3 glow = draw.glow;
            if (!draw.accent && !draw.soft) {
                if (piece.kind == PieceKind::Neon) {
                    if (!look.neonFromSeed) {
                        color = look.colors.at(kind);
                        glow = color * 3.0F;
                    }
                } else {
                    color *= look.colors.at(kind) / glm::max(PieceColor(piece.kind), vec3(1e-4F));
                }
            }
            std::shared_ptr<const Material> material = draw.ad >= 0 ? palette.GetPoster(draw.ad) : nullptr;
            if (material == nullptr) {
                material = draw.pane && assets.windows != nullptr
                               ? assets.windows->Get(RoomOf(params.style), draw.glow != vec3(0.0F), draw.panorama,
                                                     draw.cornerLow, draw.cornerHigh, draw.outward < 0)
                               : glow == vec3(0.0F) ? palette.Get(color, draw.finish, draw.pattern)
                                                    : palette.GetGlowing(color, glow, draw.finish);
            }
            Transform placed = draw.transform;
            placed.position *= unitsPerMeter;
            placed.scale *= unitsPerMeter;
            Group& group = groups[{mesh, material.get()}];
            group.mesh = mesh;
            group.material = material;
            group.transforms.push_back(placed);
        }
    }
    if (!build.shown.empty()) {
        vec3 low = build.shown.front().minimum;
        vec3 high = build.shown.front().maximum;
        for (const KitPiece& piece : build.shown) {
            low = glm::min(low, piece.minimum);
            high = glm::max(high, piece.maximum);
        }
        build.size = high - low;
    }
    for (auto& [key, group] : groups) {
        build.batches.emplace_back(*group.mesh, gsl_lite::not_null{group.material}, group.transforms);
    }
    return build;
}

}  // namespace mechapunk
