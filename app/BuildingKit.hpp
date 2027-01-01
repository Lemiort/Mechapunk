#pragma once

// The elemental pieces of the building lab's buildings
// (mechapunk-buildings): the masses of a style (KitPlan.hpp) are built from
// these - floor slabs and their edges, wall piers, sills and lintels,
// recessed glass with mullions, fins, louvres, decks, parapets, signs and
// roof gear - and the generator that puts them together. The game does not
// use it yet.
//
// Lot meters, as in KitPlan.hpp. Pieces come out centred on the lot.

#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "HallGlass.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {

enum class PieceKind : std::uint8_t {
    Slab,      // floor slab and its edge
    Wall,      // solid wall: piers, spandrels, lintels, columns
    Glass,     // a window pane, opaque from outside
    Spandrel,  // dark glass over a slab edge on curtain walls
    Frame,     // mullions, window frames, copings, posts
    Fin,       // vertical fins, crown blades
    Louvre,    // slats
    Rail,      // walkway and parking rails
    Parapet,
    Roof,      // roof slabs, canopies and roof gear
    Beacon,    // a red light on a mast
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
    ShopShelf,      // a bare shop shelf; the room's goods go on it (ShelfGoods.hpp)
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
    BarShelf,       // a back bar: a mirror and shelves for the bar's bottles
    FoodCounter,    // a kiosk's serving counter under a lit menu board
    Emblem,         // the city's emblem on a wall inside City Hall
    Carton,         // the standard box goods are stored in (CartonShelves.hpp)
    Bottle,         // a bottle on a back bar (ShelfGoods.hpp)
    ArcadeCabinet,  // an arcade machine
    Charger,        // a charging post a robot stands at
};
inline constexpr int kOrnaments = 58;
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

// A paint of its own, over the look of the piece's kind.
enum class Paint : std::uint8_t {
    OfKind,
    Panel,       // dark blue steel panels
    PanelLight,  // the same, a shade lighter
    Dark,        // near black: grilles, the ground behind lights
    Red,
    Gold,
    WarmLight,   // lit from behind
    RedLight,
    Count,
};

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
    // A panorama pane at an outside corner of its floor, where the glass
    // turns onto the next wall: its low end (toward -x or -z) does, its high
    // end does, or both. The room drawn behind it ends there in glazing.
    bool cornerLow{false};
    bool cornerHigh{false};
    // Which way a panorama pane faces out along its thin axis (+1 toward +x
    // or +z, -1 the other way): seen from inside it is clear glass.
    std::int8_t outward{};
    // Part of a door on the street: the cutaway shows it whole.
    bool door{false};
    // Where a street door stands in this pane, from its low end; none at 0, 0.
    float doorFrom{};
    float doorTo{};
    // A Sign's poster (SignAds.hpp); -1 for none.
    int ad{-1};
    Paint paint{Paint::OfKind};
    HallBox hall{};  // The tall hall behind a pane.
};

// Whether a piece goes when the floor `open` is cut at the height `cut`. A painted
// panel runs over several floors and names the last: it stays up to the cut.
[[nodiscard]] inline bool GoneAbove(const KitPiece& piece, std::uint32_t open, float cut) {
    return piece.minimum.y >= cut || (piece.floor > open && piece.paint == Paint::OfKind);
}

[[nodiscard]] std::vector<KitPiece> GenerateBuilding(const KitParams& params);

// The glass turns a corner only where the next wall's panorama glass meets it
// there: a flagged end (KitPiece::cornerLow, cornerHigh) with no flagged end
// of a pane across it on its floor - a shopfront's pier stands there, or plain
// wall - loses its flag. GenerateBuilding's last step (KitCorners.cpp).
void KeepTurningCorners(std::vector<KitPiece>& pieces);

}  // namespace mechapunk