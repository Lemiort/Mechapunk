// REQ-288
// See SimpleBuilding.hpp.

#include "SimpleBuilding.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <glm/geometric.hpp>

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

constexpr std::uint32_t kLightSteps = 42;  // SimpleFacade.fsh's kSteps.

// InteriorWindow.fsh's dice.
std::uint32_t Hash(std::uint32_t x, std::uint32_t y, std::uint32_t z) {
    std::uint32_t h = (x * 2654435761U) ^ (y * 2246822519U) ^ (z * 3266489917U);
    h ^= h >> 15U;
    h *= 2246822519U;
    h ^= h >> 13U;
    h *= 3266489917U;
    h ^= h >> 16U;
    return h;
}
float Roll(std::uint32_t h, std::uint32_t salt) { return static_cast<float>(Hash(h, salt, 7U) & 65535U) / 65535.0F; }
std::uint32_t Step(float at) { return static_cast<std::uint32_t>(static_cast<int>(std::floor(at + kDiceNudge)) + 100000); }

// Which of SimpleFacade.fsh's lights (InteriorWindow.fsh's LightColor).
std::uint32_t LightIndex(std::uint32_t lamp, WindowRoom room) {
    const float r = Roll(lamp, 11U);
    if (room == WindowRoom::Leisure && r < 0.5F) {
        return r < 0.25F ? 0 : 1;
    }
    return r < 0.5F ? 2 : r < 0.7F ? 3 : r < 0.88F ? 4 : 5;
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
            if (KitPiece& pane = own.back(); pane.hall.picture != HallPicture::None) {
                // Before the wall's picture, which has no glass here. REQ-319
                const bool alongX = pane.maximum.z - pane.minimum.z < pane.maximum.x - pane.minimum.x;
                const float out = static_cast<float>(pane.outward) * (params.wallThickness + 0.1F);
                const vec3 move{alongX ? 0.0F : out, 0.0F, alongX ? out : 0.0F};
                pane.minimum += move;
                pane.maximum += move;
            }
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

vec3 Placement::Turned(vec3 direction) const {
    switch (facing) {
        case 1: return {direction.z, direction.y, -direction.x};
        case 2: return {-direction.x, direction.y, -direction.z};
        case 3: return {-direction.z, direction.y, direction.x};
        default: return direction;
    }
}

void LightWindows(SimpleForm& form, const KitParams& params, std::span<const KitPiece> pieces, const Facades& facades,
                  const Placement& placement, float litShare) {
    std::vector<const SimpleWall*> walls(facades.walls.size(), nullptr);
    std::uint32_t cells = 0;
    for (SimpleWall& wall : form.walls) {
        wall.firstCell = cells;
        cells += wall.wall.cells * (wall.wall.endFloor - wall.wall.firstFloor);
        walls[wall.facade] = &wall;
    }
    form.windows.assign(cells, {});
    for (const WallPane& at : facades.panes) {
        if (walls[at.wall] == nullptr) {
            continue;
        }
        const FacadeWall& wall = walls[at.wall]->wall;
        const KitPiece& pane = pieces[at.piece];
        const vec3 size = pane.maximum - pane.minimum;
        const vec3 center = placement.ToWorld((pane.minimum + pane.maximum) * 0.5F) / placement.unitsPerMeter;
        glm::uvec2 dice{0U};
        std::uint32_t lamp = 0;
        if (pane.kind == PieceKind::Panorama) {
            // The pane's box turns with the building, not with its wall.
            const bool thinX = size.x < size.z;
            const vec3 out = placement.Turned(thinX ? vec3{1.0F, 0.0F, 0.0F} : vec3{0.0F, 0.0F, 1.0F});
            const vec3 along = placement.Turned(thinX ? vec3{0.0F, 0.0F, 1.0F} : vec3{1.0F, 0.0F, 0.0F});
            const std::uint32_t storey = Step(center.y * 2.0F);
            const std::uint32_t face = Step(glm::dot(center, out) * 2.0F);
            dice = {Hash(Step(glm::dot(center, along) * 2.0F), storey, face), ((storey - 99000U) << 20U) | face};
            lamp = Hash(storey, face, 3U);
        } else {
            lamp = Hash(Step(center.x * 3.0F), Step(center.y * 3.0F), Step(center.z * 3.0F));
            dice = {lamp, 0U};
        }
        WindowCell& cell = form.windows[walls[at.wall]->firstCell + (at.row * wall.cells) + at.column];
        cell.dice.at(at.number) = dice;
        if (WindowLit(params.seed, pane.floor, pane.index, litShare)) {
            const auto step = static_cast<std::uint32_t>(std::lround(Roll(lamp, 12U) * static_cast<float>(kLightSteps - 1)));
            cell.light.at(at.number) = static_cast<std::uint8_t>(1 + (LightIndex(lamp, wall.kind.room) * kLightSteps) + step);
        }
    }
}

}  // namespace mechapunk
