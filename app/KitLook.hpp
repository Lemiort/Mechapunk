#pragma once

// REQ-117
// How the building kit's pieces look (task S, step S2): the colour of each
// kind of piece, the building's neon, which windows are lit at night, and
// each piece as a draw - a box, or an ornament's mesh fitted into the
// piece's box and turned out of its wall. Shared by the building lab and
// the city view; lengths in meters on the lot, as the pieces.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "Finish.hpp"
#include "Transform.hpp"

namespace mechapunk {

// Light from a lit window at night, and the share of windows lit.
inline constexpr glm::vec3 kKitWindowLight{0.55F, 0.42F, 0.25F};
inline constexpr float kKitLitShare = 0.4F;

// The colour a kind of piece is painted: brick walls, stone trim, dark steel
// window frames, bronze ornaments, off-white air conditioners, under neon.
[[nodiscard]] glm::vec3 PieceColor(PieceKind kind);
// How a kind of piece reflects light: walls, slabs and roofs matte, painted
// steel (frames, fins, louvres, rails, the clutter) satin, glass and lit
// tubes glossy.
[[nodiscard]] Finish PieceFinish(PieceKind kind);
// What a kind of piece is made of: brick walls, concrete slabs and parapets,
// gravel roofs and laminate floors inside. Painted steel (frames, fins,
// louvres, rails, clutter) and inside walls are plain paint.
[[nodiscard]] Pattern PiecePattern(PieceKind kind);
// How a paint looks, whatever it is on; nothing for Paint::OfKind.
struct PaintLook {
    glm::vec3 color{1.0F};
    glm::vec3 glow{0.0F};
    Finish finish{Finish::Satin};
    Pattern pattern{Pattern::None};
};
[[nodiscard]] std::optional<PaintLook> LookOfPaint(Paint paint);
// A bright colour for each kind's lines in the lab, round the colour wheel.
[[nodiscard]] glm::vec3 KindLineColor(PieceKind kind);
// The neon a building takes, picked by its seed.
[[nodiscard]] glm::vec3 KitNeon(std::uint64_t seed);
// Whether a window pane is lit, fixed per pane: a hash of the building, the
// floor and the pane.
[[nodiscard]] bool WindowLit(std::uint64_t seed, std::uint32_t floor, std::uint32_t index,
                             float share = kKitLitShare);

// An ornament mesh's box as it was loaded.
struct KitMeshBounds {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{1.0F};
};
// The ornament meshes there are: those not loaded are drawn as boxes; an
// ornament with a lit part has an accent mesh drawn glowing over it, and
// furniture with padding a soft mesh (`<name>_soft.obj`) drawn in fabric;
// the bounds are those of the mesh, its soft and its dark part together.
struct KitMeshes {
    std::array<std::optional<KitMeshBounds>, kOrnaments> bounds{};
    std::array<bool, kOrnaments> accent{};
    std::array<bool, kOrnaments> soft{};
    std::array<bool, kOrnaments> dark{};  // black rubber and plastic (`<name>_dark.obj`)
};

// The fabric of a piece of furniture's soft part: bedding on beds, upholstery
// in a few colours, one a piece, on the rest.
[[nodiscard]] glm::vec3 UpholsteryColor(Ornament ornament, std::uint32_t index);

// Black rubber and plastic: an ornament's dark part.
inline constexpr glm::vec3 kDarkPart{0.018F, 0.018F, 0.021F};
// Plain cardboard and wrapping paper.
inline constexpr glm::vec3 kCardboard{0.44F, 0.33F, 0.21F};

// A piece as drawn: the cube (Ornament::None) or an ornament's mesh or its
// accent, in a colour, glowing when `glow` is not black.
struct KitDraw {
    Ornament ornament{Ornament::None};
    bool accent{false};
    bool soft{false};  // the ornament's soft part (KitMeshes::soft)
    bool dark{false};  // its dark part (KitMeshes::dark)
    glm::vec3 color{0.0F};
    glm::vec3 glow{0.0F};
    int ad{-1};  // the sign's poster (KitPiece::ad)
    Transform transform;  // Meters on the lot; the cube's base sits on y.
    // A window pane (Glass or Panorama) and the floor it is on: the city
    // draws a room behind it (InteriorWindows.hpp), a hall behind panorama.
    bool pane{false};
    bool panorama{false};
    // A panorama pane at an outside corner (KitPiece::cornerLow, cornerHigh):
    // its room ends in the next wall's glazing at that end.
    bool cornerLow{false};
    bool cornerHigh{false};
    std::int8_t outward{};  // KitPiece::outward
    std::uint32_t floor{};
    Finish finish{Finish::Matte};
    Pattern pattern{Pattern::None};
    HallView hall{};  // The tall hall behind the pane.
};
// How a pane sees the hall behind it. REQ-319
[[nodiscard]] HallView ViewOf(const KitPiece& pane);

// The mesh fitted into the piece's box, its front turned out of the wall.
[[nodiscard]] Transform FitOrnament(const KitMeshBounds& mesh, const KitPiece& piece);
// Every piece of a building as draws; `seed` is its params' seed.
[[nodiscard]] std::vector<KitDraw> LookOf(std::span<const KitPiece> pieces, std::uint64_t seed,
                                          const KitMeshes& meshes, float litShare = kKitLitShare);

// How high the building's street sign hangs, in meters above the ground (task
// S6, step S6f, after the old massing's rule): 60% of the height, but never
// above the floors whose street face - the kit's masses reaching furthest
// toward the street - stands whole within 4 m of the lot's middle, or it
// would float beside a setback or between twin towers; never under 2 m.
[[nodiscard]] float SignHeightMeters(const KitParams& params);

}  // namespace mechapunk
