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
#include "ObjectList.hpp"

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

// The pictures the viewer takes of City Hall: as the square sees it, by day and
// at night, its side, and its windows from near. REQ-304
struct LabView {
    const char* name;
    glm::vec3 along;
    float hour;
    float distance;  // Of the whole view's.
    int open{-1};    // The floor it is opened at; whole when negative.
    glm::vec3 aim{0.0F};  // From the middle of the object, in meters.
};
inline constexpr std::array<LabView, 12> kCivicViews{{{"hall", {0.12F, 0.0F, -1.0F}, 22.5F, 0.2F, -1, {0.0F, -65.0F, 0.0F}},
                                                     {"front", {0.0F, 0.0F, -1.0F}, 15.0F, 1.0F},
                                                     {"night", {0.35F, 0.0F, -1.0F}, 22.5F, 1.0F},
                                                     {"side", {-1.0F, 0.0F, -0.45F}, 15.0F, 1.0F},
                                                     {"windows", {0.3F, 0.0F, -1.0F}, 15.0F, 0.32F},
                                                     {"windows at night", {0.3F, 0.0F, -1.0F}, 22.5F, 0.32F},
                                                     {"inside entrance", {0.25F, -0.7F, -1.0F}, 13.0F, 0.42F, 0},
                                                     {"inside grand stair", {0.25F, -0.6F, -1.0F}, 13.0F, 0.42F, 1},
                                                     {"inside galleries", {0.25F, -0.7F, -1.0F}, 13.0F, 0.42F, 3},
                                                     {"inside mayor", {0.25F, -0.9F, 1.0F}, 13.0F, 0.42F, 8},
                                                     {"inside offices", {0.25F, -0.9F, -1.0F}, 13.0F, 0.5F, 15},
                                                     {"inside halls", {0.25F, -0.9F, -1.0F}, 13.0F, 0.5F, 29}}};
// An office building's: one of its floors opened. REQ-317
inline constexpr std::array<LabView, 1> kOfficeViews{{{"inside", {0.25F, -0.9F, -1.0F}, 13.0F, 0.24F, 3}}};
// From the street, at the glass before a tall hall. REQ-319
inline constexpr std::array<LabView, 3> kHallViews{
    {{"front", {0.3F, 0.0F, -1.0F}, 15.0F, 0.6F, -1, {0.0F, -3.0F, 0.0F}},
     {"night", {0.3F, 0.0F, -1.0F}, 22.5F, 0.6F, -1, {0.0F, -3.0F, 0.0F}},
     {"hall", {0.12F, 0.0F, -1.0F}, 22.5F, 0.35F, -1, {0.0F, -8.5F, 0.0F}}}};
[[nodiscard]] constexpr std::span<const LabView> ViewsOf(LabStyle style) {
    switch (style) {
        case LabStyle::Mall:
        case LabStyle::Cinema:
        case LabStyle::Theater: return kHallViews;
        case LabStyle::CityHall: return kCivicViews;
        case LabStyle::OfficeTower:
        case LabStyle::Skyscraper:
        case LabStyle::PoliceStation: return kOfficeViews;
        default: return {};
    }
}
// REQ-307
inline constexpr std::array<LabView, 7> kStationViews{
    {{"front", {0.35F, 0.0F, 1.0F}, 15.0F, 0.75F},
     {"night", {0.35F, 0.0F, 1.0F}, 22.5F, 0.75F},
     {"side", {1.0F, 0.0F, 0.25F}, 15.0F, 0.9F},
     {"rear", {-0.45F, 0.0F, -1.0F}, 13.0F, 0.8F},
     {"inside", {0.1F, 0.0F, 1.0F}, 13.0F, 0.085F, -1, {0.0F, -10.5F, -31.0F}},
     {"platforms", {0.12F, 0.0F, -1.0F}, 13.0F, 0.14F, -1, {0.0F, -2.0F, 5.0F}},
     {"without its vault", {0.45F, 0.0F, 1.0F}, 13.0F, 0.75F, 0}}};
inline constexpr std::array<LabView, 4> kIntercityViews{
    {{"nose", {-0.6F, 0.0F, -1.0F}, 13.0F, 0.17F, -1, {0.0F, 0.0F, 33.0F}},
     {"nose at night", {-0.6F, 0.0F, -1.0F}, 22.5F, 0.17F, -1, {0.0F, 0.0F, 33.0F}},
     {"side", {-1.0F, 0.0F, -0.1F}, 13.0F, 0.13F, -1, {0.0F, 0.0F, 18.0F}},
     {"middle cars", {-1.0F, 0.0F, -0.6F}, 13.0F, 0.2F}}};
[[nodiscard]] constexpr std::span<const LabView> ViewsOf(ObjectKind kind) {
    switch (kind) {
        case ObjectKind::StationHall: return kStationViews;
        case ObjectKind::IntercityTrain: return kIntercityViews;
        default: return {};
    }
}
// What the city hangs on a building besides its pieces: City Hall's clock, at ten
// past ten, and emblem. Empty for any other style. REQ-306
[[nodiscard]] std::vector<MeshBatch> CivicSignBatches(const KitParams& params, ModelCache& models, RenderAssets& assets,
                                                      float unitsPerMeter);

// The same lot as a site with `floors` standing, as the city draws one.
[[nodiscard]] LabBuild BuildLabSite(std::uint32_t floors, const KitParams& params, RenderAssets& assets,
                                    float unitsPerMeter);

}  // namespace mechapunk
