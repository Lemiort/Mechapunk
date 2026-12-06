#pragma once

// The building generator of the building lab (mechapunk-buildings): a
// building built from elemental pieces - floor slabs, wall piers, sills and
// lintels, recessed glass with mullions, fins, louvres, rails, parapets and
// roof gear - along the outline of each floor's plate (sim/BuildingForm.hpp).
// Every size is a parameter, so the lab can show what each one does. The game
// does not use it yet.
//
// Local meters: x along the street, +z toward it, y up from the ground. Floor
// f's slab is from f * floorHeight up by slabThickness; its walls stand on
// the slab up to the next floor.

#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/BuildingForm.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// How the walls are opened.
enum class FacadeKit : std::uint8_t {
    Punched,  // a window in each bay in a solid wall
    Ribbon,   // a band of glass along each floor between slab edges
    Curtain,  // glass from slab to slab, dark spandrel glass over the slabs
    Grid,     // a pier at every bay edge and the slab edges: a deep frame
    Fins,     // curtain glass with vertical fins standing off it
};
inline constexpr int kFacadeKits = 5;
[[nodiscard]] const char* FacadeKitName(FacadeKit kit);
// The kit a style gets when the lab does not choose one.
[[nodiscard]] FacadeKit KitOfStyle(sim::BuildingStyle style);

struct KitParams {
    // The building: its plates come from the simulation's recipe for these.
    sim::BuildingKind kind{sim::BuildingKind::Habitat};
    sim::BuildingStyle style{sim::BuildingStyle::Slab};
    std::uint32_t floors{8};
    std::uint64_t id{1};
    // One plate for every floor above the ground floor instead of the
    // recipe's.
    bool customPlate{false};
    sim::CorePlace core{sim::CorePlace::West};
    std::uint8_t bays[sim::kPlateSides]{6, 6, 0, 0};
    bool slimCore{false};

    // The storey.
    float floorHeight{3.2F};
    float slabThickness{0.3F};
    float slabProjection{0.15F};  // How far the slab edge stands out.
    float wallThickness{0.3F};

    // The facade.
    bool kitFromStyle{true};
    FacadeKit kit{FacadeKit::Punched};
    float windowWidth{1.6F};
    float sill{0.9F};         // Above the slab.
    float head{2.4F};         // Top of the openings, above the slab.
    float pierWidth{0.5F};    // Grid and ribbon piers at the bay edges.
    float glassRecess{0.15F}; // From the wall's face back to the glass.
    float frameWidth{0.06F};
    float mullionSpacing{1.75F};
    float finDepth{0.6F};
    float finWidth{0.12F};
    float finSpacing{1.75F};
    float shopfrontHead{2.9F};  // Street glass on the ground floor.
    float slitWidth{0.5F};      // Windows of the stair core.
    float louvreSpacing{0.3F};  // Slats of plant floors.

    // The roof.
    float parapetHeight{1.0F};
    bool roofGear{true};
    float crownHeight{3.5F};
    float spireHeight{24.0F};
};

enum class PieceKind : std::uint8_t {
    Slab,      // floor slab and its edge
    Wall,      // solid wall: piers, spandrels, lintels
    Glass,     // a window pane, opaque from outside
    Spandrel,  // dark glass over a slab edge on curtain walls
    Frame,     // mullions and window frames
    Fin,       // vertical fins and crown blades
    Louvre,    // slats of a plant floor
    Rail,      // the rail of an open gallery
    Parapet,
    Roof,      // roof slabs and roof gear
    Beacon,    // a red light on an aerial or a spire
};
inline constexpr int kPieceKinds = 11;

// An axis-aligned block. `floor` is the floor it belongs to (pieces on a
// roof belong to the floor under it), so a cutaway can hide everything from
// a floor up; `index` tells window panes apart for lighting.
struct KitPiece {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
    PieceKind kind{PieceKind::Wall};
    std::uint32_t floor{};
    std::uint32_t index{};
};

// The plate of a floor as the lab builds it.
[[nodiscard]] sim::FloorPlate KitPlate(const KitParams& params, std::uint32_t floor);
[[nodiscard]] sim::CorePlace KitCore(const KitParams& params);

[[nodiscard]] std::vector<KitPiece> GenerateBuilding(const KitParams& params);

}  // namespace mechapunk
