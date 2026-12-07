#pragma once

// The building generator of the building lab (mechapunk-buildings). A
// building stands on a lot of 1 x 1 m tiles, a rectangle of the street
// grid like a lot in a city builder. Its style is an architect's recipe:
// the lot sizes it accepts (some styles take any size from a minimum, some
// one fixed size), and the masses it puts on the lot - a block, a tower on a
// base, wings, a glass lobby, a windowless hall, an open parking deck. The
// masses are built from elemental pieces: floor slabs and their edges, wall
// piers, sills and lintels, recessed glass with mullions, fins, louvres,
// decks, parapets, signs and roof gear. Every size is a parameter, so the
// lab can show what each one does. The game does not use it yet.
//
// Lot meters: x along the street (0 at the lot's west edge), z from the back
// of the lot (0) to the street (the lot's depth), y up. Pieces come out
// centred on the lot.

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

enum class LabStyle : std::uint8_t {
    Dorm,           // a plain block of small rooms, any size from its minimum
    Slab,           // a long apartment block
    Setback,        // a block that steps back from the street every few floors
    Terraced,       // a terrace a floor on the street side
    Gallery,        // deck access: open walkways along the street side
    PointTower,     // a square tower on a low base
    Skyscraper,     // a luxury tower on a podium, with setbacks, crown and spire
    TwinTowers,     // two towers on one podium, joined by a skybridge
    OfficeTower,    // a curtain-walled office block with a recessed top
    Shed,           // a workshop: one tall hall with roof lights
    Mall,           // a big box with a glass atrium and parking on the roof
    MiniMarket,     // a small shop with a canopy and a sign
    Cinema,         // a glass lobby before a windowless auditorium
    Theater,        // a colonnaded lobby, an auditorium and a fly tower
    PoliceStation,  // one fixed size: narrow windows, a mast
    Hospital,       // wings round a central bar, a helipad on top
    Warehouse,      // a tall shed behind a yard, loading docks, a small office
    Factory,        // a production hall with a sawtooth roof, offices, a chimney
};
inline constexpr int kLabStyles = 18;

// How the walls of a block are opened.
enum class FacadeKit : std::uint8_t {
    Punched,  // a window in each bay of a solid wall
    Ribbon,   // a band of glass along each floor
    Curtain,  // glass from slab to slab, dark glass over the slab edges
    Grid,     // a pier at every bay edge: a deep frame
    Fins,     // curtain glass with vertical fins standing off it
    Blank,    // no windows
    Deco,     // art deco: piers standing out the whole height, dark panels
              // between the windows, so the building reads in vertical lines
    Panoramic,  // offices: clear glass floor to ceiling, flush, in wide panes
    Louvres,    // machine floors: a blind wall behind horizontal blades
};
inline constexpr int kFacadeKits = 9;
[[nodiscard]] const char* FacadeKitName(FacadeKit kit);

// What a mass of the building is.
enum class MassKind : std::uint8_t {
    Block,  // floors with the style's facade
    Glass,  // a lobby or atrium: curtain glass
    Hall,   // one tall room with no floors inside and no windows
    Open,   // a parking deck: slabs and a parapet, open between
};

// A box of the building on the lot, in whole tiles: `x0`..`x1` and
// `z0`..`z1` meters, floors `firstFloor` to `endFloor` (past the last).
struct Mass {
    int x0{};
    int x1{};
    int z0{};
    int z1{};
    std::uint32_t firstFloor{};
    std::uint32_t endFloor{};
    MassKind kind{MassKind::Block};
    // A block of a megatower wears its own facade, not its style's.
    bool ownFacade{false};
    FacadeKit facade{FacadeKit::Punched};
};

// What an architect may do with a style.
struct StyleRules {
    const char* name{};
    // The lot: from the minimum to the maximum; a style of one fixed size has
    // equal ends.
    int minWidth{};
    int maxWidth{};
    int minDepth{};
    int maxDepth{};
    std::uint32_t minFloors{};
    std::uint32_t maxFloors{};
    FacadeKit kit{FacadeKit::Punched};
    bool shopfront{false};  // Street glass on the ground floor.
    bool deck{false};       // Open walkways along the street side.
};
[[nodiscard]] const StyleRules& RulesOf(LabStyle style);

// How a megatower's bodies rise: one height; a pyramid, the middle
// tallest and mirrored; a ramp rising from one side to the other; a spiral
// rising round the ring, each body a few floors above the one before.
enum class TowerShape : std::uint8_t { FromSeed, Level, Pyramid, Ramp, Spiral };

// The windows of the cyberpunk homes (apartment slab, setback block,
// terraced, deck access), in place of the tenements' sash windows. Each building wears
// two: the slab one on its long faces and the other on its ends; a setback
// or terraced block changes from one to the other tier by tier.
enum class HomeWindow : std::uint8_t {
    FromSeed,
    Pods,     // glass boxes standing out of the wall, a steel hood over each
    Bands,    // a band of dark glass along each floor, a sunshade over it, a lit line under it
    Slits,    // two tall narrow slots deep in the concrete in each bay
    Portals,  // a square window in a deep concrete frame, some behind a shutter
};
inline constexpr int kHomeWindows = 5;

struct KitParams {
    LabStyle style{LabStyle::Dorm};
    int lotWidth{24};  // Tiles along the street.
    int lotDepth{14};  // Tiles back from it.
    std::uint32_t floors{6};
    std::uint64_t seed{1};
    // Where the front door stands along the street (lot meters from the
    // west end); unset, the middle of the front block.
    std::optional<float> doorX;

    // The massing.
    std::uint32_t podiumFloors{3};
    float towerShare{0.5F};       // A tower's side as a share of the lot's.
    TowerShape towerShape{TowerShape::FromSeed};
    HomeWindow homeWindow{HomeWindow::FromSeed};  // The cyberpunk homes' first window.
    std::uint32_t setbackEvery{5};
    int setbackStep{3};           // Meters a setback or terrace steps in.
    int wingWidth{14};

    // The storey.
    float floorHeight{3.2F};
    float slabThickness{0.3F};
    float slabProjection{0.15F};  // How far the slab edge stands out.
    float wallThickness{0.3F};

    // The facade.
    bool kitFromStyle{true};
    FacadeKit kit{FacadeKit::Punched};
    float windowWidth{1.6F};
    float sill{0.9F};          // Above the slab.
    float head{2.4F};          // Top of the openings, above the slab.
    float bayWidth{3.5F};
    float pierWidth{0.5F};
    float glassRecess{0.15F};  // From the wall's face back to the glass.
    float frameWidth{0.06F};
    float mullionSpacing{1.75F};
    float finDepth{0.6F};
    float finWidth{0.12F};
    float finSpacing{1.75F};
    float shopfrontHead{2.9F};
    float louvreSpacing{0.3F};
    float pierDepth{0.4F};  // How far art deco piers stand out of the wall.

    // The city's marks on it.
    std::uint32_t crownSteps{2};  // Ziggurat steps at the top of a block or tower.
    bool neon{true};              // Neon up the corners and along the roof lines.
    float clutter{0.7F};          // AC units and pipes bolted onto the walls (0 to 1).
    bool bladeSigns{true};        // Vertical signs standing out over the street.
    bool billboards{true};        // Billboards and dishes on the roofs.
    bool ornaments{true};         // Ornaments modelled in Forma.
    bool windowFrames{true};      // Homes' windows framed, with sills (Forma).
    bool bevels{true};            // Megatowers' steps and overhangs sloped, not square.
    bool interiors{true};         // Rooms inside the homes (LabInterior.hpp).
    // How many homes of each type are wanted: studio, one, two and three
    // bedrooms (LabInterior.hpp).
    std::array<std::uint16_t, 4> demand{30, 30, 12, 4};
    std::uint32_t dormPerShower{6};   // Dorm residents a shower serves.
    std::uint32_t dormPerKitchen{16};  // Dorm residents a shared kitchen serves.

    // The roof.
    float parapetHeight{1.0F};
    bool roofGear{true};
    float spireHeight{24.0F};
};

// A style's own lot, floors, storey and facade, to start from.
[[nodiscard]] KitParams DefaultsOf(LabStyle style);
// The lot and floors brought inside the style's rules.
[[nodiscard]] KitParams Clamped(KitParams params);
// The masses the style puts on the lot (after `Clamped`).
[[nodiscard]] std::vector<Mass> MassingOf(const KitParams& params);

enum class PieceKind : std::uint8_t {
    Slab,      // floor slab and its edge
    Wall,      // solid wall: piers, spandrels, lintels, columns
    Glass,     // a window pane, opaque from outside
    Spandrel,  // dark glass over a slab edge on curtain walls
    Frame,     // mullions, window frames, copings, posts
    Fin,       // vertical fins, crown blades, spires
    Louvre,    // slats
    Rail,      // walkway and parking rails
    Parapet,
    Roof,      // roof slabs, canopies and roof gear
    Beacon,    // a red light on a mast or a spire
    Sign,      // a lit sign
    Neon,      // neon tubes: the building's own colour
    Clutter,   // AC units, pipes, dishes bolted on over the years
    Panorama,  // clear office glass
    Partition,  // inside walls: corridors, party walls, the core
    Finish,     // floor finishes inside
    Furniture,  // furniture and fittings (Forma meshes)
};
inline constexpr int kPieceKinds = 18;

// An axis-aligned block, in meters, centred on the lot. `floor` is the
// floor it belongs to (a roof belongs to the floor under it), so a cutaway
// can hide everything from a floor up; `index` tells window panes apart.
// Ornaments modelled in Forma (`assets/forma/*.forma`, exported to
// `assets/models/deco/<name>.obj`): a piece with one is that mesh fitted into
// the piece's box, turned to face out of its wall.
enum class Ornament : std::uint8_t {
    None,
    Sunburst,       // a fan of rays over a door
    Chevron,        // a 2 m tile of a chevron frieze
    Relief,         // a fluted spandrel panel with a diamond
    Spire,          // a stepped needle with fins
    Portal,         // a stepped frame round the front door
    Mask,           // a robot face corbel
    Vent,           // an exhaust stack on a roof
    WindowCross,    // a casement pair under top lights, with a sill and a hood
    WindowGrid,     // a steel window of small panes
    WindowFrench,   // tall doors behind a Juliet railing
    WindowShutter,  // a roller shutter half down
    AirCon,         // an outdoor air conditioner on brackets
    SashOne,        // a sash window, one pane over one
    SashTwo,        // a sash window, two panes over two
    SashSix,        // a sash window, six panes over six
    Surround,       // a stone lintel and sill round a sash window
    Grille,         // security bars across a window
    WindowUnit,     // an air conditioner in a raised sash, folding panels, a bracket
    BoxFan,         // a box fan standing in an open window
    Brace,          // a steel truss propping an overhang
    BevelDown,      // a sloped skirt where a wall steps in
    BevelUp,        // a sloped underside where a block sits on a narrower floor
    // Furniture of the interiors; most have lit parts in `<name>_accent.obj`.
    Bed,            // a double bed with a padded headboard
    BedSingle,      // a single bed
    Sofa,           // a low sofa
    Desk,           // a desk with a monitor
    Chair,          // a chair
    Wardrobe,       // a wardrobe
    Kitchen,        // a kitchen run with wall cabinets
    Fridge,         // a tall fridge
    Table,          // a dining table
    Toilet,         // a wall-hung toilet
    Shower,         // a shower behind glass
    Washbasin,      // a vanity basin under a mirror
    WallScreen,     // a flat screen on a wall
    ShopShelf,      // a stocked shop shelf
    ShopCounter,    // a shop counter with a till
    Bench,          // a lobby bench
    Plant,          // a potted plant
    // Furniture of workplaces and venues.
    Workbench,      // a workbench under a pegboard of tools
    Machine,        // a machining centre with a stack light
    Rack,           // a bay of pallet racking, 4 m high
    SeatRow,        // six cinema or theatre seats
    HospitalBed,    // a hospital bed with a drip stand and a monitor
    DoorFrame,      // jambs, a head and trims round a door in a wall
    Door,           // a panelled door leaf with lever handles and a keypad
    ClothesRack,    // a rail of hanging garments
    CafeTable,      // a small table on one pedestal
    Stool,          // a bar stool
    BarCounter,     // a bar counter with a foot rail
    BarShelf,       // a back bar: a mirror and shelves of lit bottles
    FoodCounter,    // a kiosk's serving counter under a lit menu board
};
inline constexpr int kOrnaments = 53;
// The mesh's file name without the extension ("" for None).
[[nodiscard]] const char* OrnamentName(Ornament ornament);
// The size a mesh was modelled at (m): width along x, height, depth along
// z; `lift` is how far above the floor its lowest part hangs.
struct ModelSize {
    float width{1.0F};
    float height{1.0F};
    float depth{1.0F};
    float lift{0.0F};
};
[[nodiscard]] ModelSize ModelSizeOf(Ornament ornament);

struct KitPiece {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
    PieceKind kind{PieceKind::Wall};
    std::uint32_t floor{};
    std::uint32_t index{};
    Ornament ornament{Ornament::None};
    // Quarter turns of an ornament's front: 0 toward +z (the street), 1 +x,
    // 2 -z, 3 -x.
    std::uint8_t facing{};
};

[[nodiscard]] std::vector<KitPiece> GenerateBuilding(const KitParams& params);

}  // namespace mechapunk
