// REQ-260

#include "LabBuilding.hpp"

#include "CartonShelves.hpp"
#include "CentreLook.hpp"
#include "StreetFront.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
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

// A stock to show on the racks of an open warehouse, which here belongs to no city.
sim::StockCounts ExampleStock() {
    sim::StockCounts stock{};
    stock.at(static_cast<std::size_t>(sim::ItemKind::Plate)) = 60;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Bottle)) = 160;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Meal)) = 420;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Snack)) = 640;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Coolant)) = 900;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Wrench)) = 12;
    stock.at(static_cast<std::size_t>(sim::ItemKind::BodyPart)) = 24;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Garment)) = 16;
    return stock;
}

}  // namespace

// What stands behind the windows of a floor of this style, for a building
// that has no rooms of the city to read it from.
WindowRoom LabRoomOf(LabStyle style) {
    switch (style) {
        case LabStyle::Dorm: return WindowRoom::Dorm;
        case LabStyle::OfficeTower:
        case LabStyle::Skyscraper:
        case LabStyle::PoliceStation:
        case LabStyle::Hospital:
        case LabStyle::CityHall: return WindowRoom::Office;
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
    std::vector<KitPiece> parted;
    if (look.cutaway) {
        parted = PartedAtDoors(pieces, open);
        pieces = parted;
    }
    for (KitPiece piece : pieces) {
        const bool modelled = piece.ornament != Ornament::None &&
                              kit.bounds.at(static_cast<std::size_t>(piece.ornament)).has_value();
        const bool openFurniture = piece.floor == open && (piece.kind == PieceKind::Furniture || piece.door || piece.stair);
        // An ornament cannot be cut: it goes with its floor, but the open
        // floor keeps its furniture.
        if (look.cutaway && modelled && (piece.floor > open || (piece.floor == open && !openFurniture))) {
            continue;
        }
        if (look.cutaway && piece.floor >= open && !openFurniture) {
            // The open floor is cut at sill height; everything above it goes.
            if (GoneAbove(piece, open, cut)) {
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
            if (!draw.accent && !draw.soft && !draw.dark) {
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
                               ? assets.windows->Of(draw, LabRoomOf(params.style))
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
    if (look.cutaway && !look.wireframe) {
        // REQ-329
        for (const KitDraw& draw : CartonDraws(CartonsOn(build.shown, ExampleStock()))) {
            const Mesh* mesh = models.Of(draw);
            if (mesh == nullptr) {
                continue;
            }
            std::shared_ptr<const Material> material = palette.Get(draw.color, draw.finish, draw.pattern);
            Group& group = groups[{mesh, material.get()}];
            group.mesh = mesh;
            group.material = material;
            group.transforms.push_back({.position = draw.transform.position * unitsPerMeter,
                                        .rotationDegrees = draw.transform.rotationDegrees,
                                        .scale = draw.transform.scale * unitsPerMeter});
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

std::vector<MeshBatch> CivicSignBatches(const KitParams& params, ModelCache& models, RenderAssets& assets,
                                        float unitsPerMeter) {
    std::vector<MeshBatch> batches;
    if (params.style != LabStyle::CityHall) {
        return batches;
    }
    std::vector<ObjectDraw> draws = ClockFaceDraws();
    draws.push_back(EmblemDraw());
    std::ranges::move(ClockHandDraws((10.0 * 60.0) + 10.0), std::back_inserter(draws));
    for (const ObjectDraw& draw : draws) {
        const Mesh* mesh = draw.mesh.empty() ? assets.cube.get() : models.Get(draw.mesh);
        if (mesh == nullptr) {
            continue;
        }
        Transform placed = draw.transform;
        placed.position *= unitsPerMeter;
        placed.scale *= unitsPerMeter;
        batches.emplace_back(*mesh,
                             gsl_lite::not_null{draw.glow == vec3(0.0F)
                                                    ? assets.palette->Get(draw.color, draw.finish, draw.pattern)
                                                    : assets.palette->GetGlowing(draw.color, draw.glow, draw.finish)},
                             std::vector<Transform>{placed});
    }
    return batches;
}

std::vector<MeshBatch> LotGrid(const KitParams& params, RenderAssets& assets, float unitsPerMeter) {
    auto& palette = *assets.palette;
    std::map<const Material*, std::pair<std::shared_ptr<const Material>, std::vector<Transform>>> groups;
    const auto w = static_cast<float>(params.lotWidth);
    const auto d = static_cast<float>(params.lotDepth);
    const auto line = [&](vec3 centre, vec3 size, vec3 color) {
        const auto material = palette.GetGlowing(color, color * 0.6F);
        auto& group = groups[material.get()];
        group.first = material;
        group.second.push_back(
            {.position = centre * unitsPerMeter, .rotationDegrees = vec3(0.0F), .scale = size * unitsPerMeter});
    };
    constexpr int kMargin = 20;
    const float x0 = -(w * 0.5F) - kMargin;
    const float z0 = -(d * 0.5F) - kMargin;
    const float spanX = w + (2.0F * kMargin);
    const float spanZ = d + (2.0F * kMargin);
    const auto lineColor = [](int index) {
        return (index - kMargin) % 5 == 0 ? vec3{0.2F, 0.32F, 0.36F} : vec3{0.09F, 0.12F, 0.14F};
    };
    const auto width = [](int index) { return (index - kMargin) % 5 == 0 ? 0.35F : 0.15F; };
    for (int index = 0; index <= params.lotWidth + (2 * kMargin); ++index) {
        line({x0 + static_cast<float>(index), 0.03F, z0 + (spanZ * 0.5F)}, {width(index), 0.03F, spanZ},
             lineColor(index));
    }
    for (int index = 0; index <= params.lotDepth + (2 * kMargin); ++index) {
        line({x0 + (spanX * 0.5F), 0.03F, z0 + static_cast<float>(index)}, {spanX, 0.03F, width(index)},
             lineColor(index));
    }
    const vec3 edge{0.1F, 0.9F, 1.0F};
    line({0.0F, 0.05F, -(d * 0.5F)}, {w + 0.4F, 0.05F, 0.4F}, edge);
    line({0.0F, 0.05F, d * 0.5F}, {w + 0.4F, 0.05F, 0.4F}, edge);
    line({-(w * 0.5F), 0.05F, 0.0F}, {0.4F, 0.05F, d + 0.4F}, edge);
    line({w * 0.5F, 0.05F, 0.0F}, {0.4F, 0.05F, d + 0.4F}, edge);
    std::vector<MeshBatch> batches;
    for (auto& [key, group] : groups) {
        batches.emplace_back(*assets.cube, gsl_lite::not_null{group.first}, group.second);
    }
    return batches;
}

void SubmitLotGround(RenderQueue& queue, const KitParams& params, RenderAssets& assets, float unitsPerMeter) {
    const float front = static_cast<float>(params.lotDepth) * 0.5F;
    const auto slab = [&](float along, float y, float thick, float depth, vec3 color) {
        queue.SubmitOpaqueMesh(*assets.cube,
                               Transform{.position = {0.0F, y, along * unitsPerMeter}, .rotationDegrees = vec3(0.0F),
                                         .scale = {12.0F, thick, depth}},
                               assets.palette->Get(color));
    };
    slab(0.0F, -0.02F, 0.02F, 12.0F, vec3{0.09F, 0.09F, 0.1F});
    // The street along the lot's front: a 3 m pavement and the road.
    slab(front + 1.5F, -0.005F, 0.012F, 3.0F * unitsPerMeter, vec3{0.14F, 0.14F, 0.15F});
    slab(front + 9.0F, -0.005F, 0.006F, 12.0F * unitsPerMeter, vec3{0.05F, 0.05F, 0.06F});
}

}  // namespace mechapunk
