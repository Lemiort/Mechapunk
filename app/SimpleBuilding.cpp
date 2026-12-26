// REQ-288
// See SimpleBuilding.hpp.

#include "SimpleBuilding.hpp"

#include <algorithm>
#include <cstddef>

#include "BuildingBatches.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

// Deck access: the walkways along the street side, their rails and doors.
bool OnWalkway(const KitParams& params, const KitPiece& piece) {
    const vec3 size = piece.maximum - piece.minimum;
    return params.style == LabStyle::Gallery && std::max(size.x, size.z) > 0.5F &&
           piece.maximum.z > (static_cast<float>(params.lotDepth) * 0.5F) - 2.1F;
}

// A parking deck: posts, slabs and a rail, open between.
bool OnOpenDeck(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece) {
    const float x = (piece.minimum.x + piece.maximum.x + static_cast<float>(params.lotWidth)) * 0.5F;
    const float z = (piece.minimum.z + piece.maximum.z + static_cast<float>(params.lotDepth)) * 0.5F;
    const float y = (piece.minimum.y + piece.maximum.y) * 0.5F;
    constexpr float kEdge = 0.5F;
    return std::ranges::any_of(masses, [&](const Mass& mass) {
        return mass.kind == MassKind::Open && x > static_cast<float>(mass.x0) - kEdge && x < static_cast<float>(mass.x1) + kEdge &&
               z > static_cast<float>(mass.z0) - kEdge && z < static_cast<float>(mass.z1) + kEdge &&
               y > static_cast<float>(mass.firstFloor) * params.floorHeight && y < static_cast<float>(mass.endFloor) * params.floorHeight;
    });
}

// A portico: columns and a roof standing before the walls.
bool StandsApart(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece) {
    const vec3 size = piece.maximum - piece.minimum;
    const float x = (piece.minimum.x + piece.maximum.x + static_cast<float>(params.lotWidth)) * 0.5F;
    const float z = (piece.minimum.z + piece.maximum.z + static_cast<float>(params.lotDepth)) * 0.5F;
    return piece.ornament == Ornament::None && std::min(size.x, size.z) > 0.7F &&
           std::ranges::none_of(masses, [&](const Mass& mass) {
               return x > static_cast<float>(mass.x0) && x < static_cast<float>(mass.x1) && z > static_cast<float>(mass.z0) &&
                      z < static_cast<float>(mass.z1);
           });
}

}  // namespace

bool HasOwnBox(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece) {
    // The slopes and struts round a narrower floor: they stand out by metres.
    if (piece.ornament == Ornament::Brace || piece.ornament == Ornament::BevelDown || piece.ornament == Ornament::BevelUp) {
        return true;
    }
    const vec3 size = piece.maximum - piece.minimum;
    const float narrow = std::min(size.x, size.z);
    const float wide = std::max(size.x, size.z);
    switch (piece.kind) {
        case PieceKind::Neon:
        case PieceKind::Sign:
        case PieceKind::Beacon:
        case PieceKind::Parapet: return true;
        case PieceKind::Clutter:
            return std::max(wide, size.y) > 0.5F && std::max(narrow, std::min(wide, size.y)) > 0.08F;
        case PieceKind::Roof: return narrow > 0.8F;
        case PieceKind::Slab:
        case PieceKind::Rail: return OnWalkway(params, piece) || OnOpenDeck(params, masses, piece);
        case PieceKind::Wall:
        case PieceKind::Frame:
            return OnWalkway(params, piece) || StandsOnRoof(params, masses, piece) || StandsApart(params, masses, piece) ||
                   OnOpenDeck(params, masses, piece);
        default: return false;
    }
}

std::optional<SimpleForm> MakeSimpleForm(const KitParams& params, std::span<const KitPiece> pieces, const Facades& facades,
                                         const TileCatalogue& tiles, const KitMeshes& meshes) {
    SimpleForm form;
    for (std::uint32_t index = 0; index < facades.walls.size(); ++index) {
        const FacadeWall& wall = facades.walls[index];
        if (!NeedsTile(wall.kind)) {
            continue;  // Drawn by its boxes and loose panes.
        }
        const auto tile = tiles.Find(wall.kind);
        if (!tile) {
            return std::nullopt;
        }
        form.walls.push_back({.wall = wall, .facade = index, .tile = *tile});
    }
    const std::vector<Mass> masses = MassingOf(params);
    for (const Mass& mass : masses) {
        KitDraw roof{.color = PieceColor(PieceKind::Slab), .finish = PieceFinish(PieceKind::Slab), .pattern = PiecePattern(PieceKind::Slab)};
        roof.transform = {.position = {static_cast<float>(mass.x0 + mass.x1 - params.lotWidth) * 0.5F,
                                       static_cast<float>(mass.endFloor) * params.floorHeight,
                                       static_cast<float>(mass.z0 + mass.z1 - params.lotDepth) * 0.5F},
                          .rotationDegrees = vec3{0.0F},
                          .scale = {static_cast<float>(mass.x1 - mass.x0), params.slabThickness, static_cast<float>(mass.z1 - mass.z0)}};
        form.boxes.push_back(roof);
    }
    std::vector<bool> loose(pieces.size(), false);
    for (const std::uint32_t pane : facades.loosePanes) {
        loose[pane] = true;
    }
    std::vector<KitPiece> own;
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        if (loose[index] || HasOwnBox(params, masses, pieces[index])) {
            own.push_back(pieces[index]);
            const Ornament shape = own.back().ornament;
            // Their meshes have thousands of triangles.
            if (shape == Ornament::AirCon || shape == Ornament::WindowUnit || shape == Ornament::BoxFan) {
                own.back().ornament = Ornament::None;
            }
        }
    }
    for (const KitDraw& draw : LookOf(own, params.seed, meshes)) {
        (draw.pane                                   ? form.loosePanes
         : draw.ad >= 0 || draw.glow != vec3{0.0F} ? form.lights
                                                     : form.boxes)
            .push_back(draw);
    }
    return form;
}

}  // namespace mechapunk
