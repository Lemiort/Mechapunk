#pragma once

// REQ-119
// The interiors of the building lab's buildings as a plan
// (mechapunk-buildings): an architect's problem, solved floor by floor.
// First what the building must have: a core of stairs and lifts in the part
// of the footprint every floor shares (so it runs straight up), a corridor
// through it (deck access: homes open onto the walkways), shops and a lobby
// on a shopfront's ground floor, and on a dorm's floors shared kitchens and
// shower rooms for as many residents as the floor gets. Then the homes,
// against the demand for each type (`KitParams::demand`): each strip of bays
// between the corridor and the outside wall is a bounded knapsack, homes as
// items of a whole number of bays, each worth one while its type is still
// wanted, so as many wanted homes as fit are cut, floor after floor, until
// the demand is met. A home type is a set of rooms (`LabRoomKind`), each
// with a least width and area, so how many bays a type needs depends on how
// deep the floor is: a deep tier fits bigger homes than a shallow one. Bays
// left over make homes bigger; the biggest homes take the corners, and the
// top floor favours big flats. Party walls stand on the facade's bay lines,
// between two windows.
//
// Workplaces and venues (offices, mall, market, police station, hospital,
// sheds, factory, warehouse, cinema, theater; LabInteriorWork.cpp) are
// open-plan: on every floor a bar through the middle of the part all floors
// share holds the core and the closed rooms the building needs (toilets,
// meeting rooms, cells, treatment rooms, a stock room), and the rest of the
// floor is open zones furnished by what the building does. A hall (a shed,
// an auditorium) is one room the height of its mass.
//
// The walls and furniture that turn a plan into pieces stay in the app
// (LabInterior.hpp); this is the plan alone, which lives in the sim (task
// S3), so the sim can take it.
//
// Lot meters, as in KitPlan.hpp (x along the street, z from the back of the
// lot to the street, y up), not centred.

#include <array>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {

enum class LabSpace : std::uint8_t {
    Lobby,
    Shop,
    DormRoom,
    Studio,         // one room with a kitchenette and a bed, and a bathroom
    OneBed,         // a living room, a bedroom, a kitchen, a bathroom
    TwoBed,
    ThreeBed,
    SharedKitchen,  // a dorm's kitchen for its floor
    ShowerRoom,     // a dorm's showers, toilets and basins for its floor
    // Workplaces and venues.
    Office,         // open plan: pods of desks
    Meeting,        // a table, chairs and a screen
    Restroom,       // toilet cubicles and basins
    Market,         // aisles of shelves, tills by the street
    Stock,          // shelves of goods
    Ward,           // hospital beds in rows
    Treatment,      // a bed, a basin and a desk
    Cell,           // a bunk and a toilet behind bars
    Plant,          // machines of a machine floor
    Workshop,       // workbenches and machines
    Production,     // lines of machines with benches
    Racks,          // pallet racking in aisles
    Cinema,         // a screen and rows of seats rising from it
    Auditorium,     // rows of seats rising from a stage
    Stage,          // a raised stage
    Foyer,          // a counter, benches, plants
    // Trades of a shop on the street or in a mall.
    Boutique,       // rails of clothes, shelves round the walls, a counter
    Cafe,           // a counter before a back bar, small tables
    Bar,            // a long bar with stools, a few tables
    Kiosk,          // a food court's counter with a kitchen behind
    FoodCourt,      // tables and chairs before the kiosks
    Concourse,      // a mall's street and atrium: benches, plants
    // City Hall.
    PublicHall,      // the entrance hall with the grand stair
    CouncilChamber,  // the council's dais and rows of seats rising from it
    CeremonyHall,    // a stage, seats either side of a wide aisle, banners
    MayorOffice,
    Counters,        // clerks behind counters, benches for those who wait
};
inline constexpr int kLabSpaces = 36;
[[nodiscard]] const char* LabSpaceName(LabSpace space);
// The types of home a demand is given for, Studio to ThreeBed.
[[nodiscard]] constexpr LabSpace HomeType(int index) {
    return static_cast<LabSpace>(static_cast<int>(LabSpace::Studio) + index);
}
// A shop of some trade: it opens on the street (or a mall's) with a counter.
[[nodiscard]] constexpr bool IsShop(LabSpace space) {
    return space == LabSpace::Shop || space == LabSpace::Boutique || space == LabSpace::Cafe || space == LabSpace::Bar;
}
[[nodiscard]] constexpr bool IsHome(LabSpace space) {
    return space == LabSpace::DormRoom || (space >= LabSpace::Studio && space <= LabSpace::ThreeBed);
}

// The rooms of a home. A unit that is one room (a dorm room, a shop, the
// lobby, a shared kitchen or shower room) has one `Whole`.
// A deep flat puts a dining space before its living room and a dressing
// room or study before each bedroom (`Dining`, `Storage`, `Study`); a
// dorm's shower room is a washroom with toilet and shower cubicles.
enum class LabRoomKind : std::uint8_t {
    Whole,
    Entry,
    Hall,
    Bathroom,
    Kitchen,
    Living,
    Bedroom,
    Dining,
    Storage,
    Study,
    Washroom,
    ToiletCubicle,
    ShowerCubicle,
    // An office floor's rooms (LabInteriorOffices.cpp).
    TeamBay,
    Cabinet,
    MeetingRoom,
    Pantry,
    Toilets,
};
[[nodiscard]] const char* LabRoomName(LabRoomKind kind);

struct LabRect {
    float x0{};
    float x1{};
    float z0{};
    float z1{};
    [[nodiscard]] float Width() const { return x1 - x0; }
    [[nodiscard]] float Depth() const { return z1 - z0; }
};

// A room or a wall inside a unit, in the unit's own frame: `x` (u) along
// the unit from its end nearer the door, `z` (v) from the wall with its
// door to the far wall (the windows of a home).
struct LabRoom {
    LabRoomKind kind{LabRoomKind::Whole};
    LabRect local;
};
struct LabWall {
    LabRect local;
    bool lintel{false};  // Only over a door: from the door's head up.
    float height{};      // A cubicle's low partition this tall; 0: up to the ceiling.
};

// A way out of a room of an office zone, local: its middle, the way it leads
// and the room it opens on (-1: the open floor).
struct LabDoor {
    float u{};
    float v{};
    float du{};
    float dv{};
    int from{};
    int to{-1};
};

// How a unit is walled: a home between party walls on the bay lines; an
// open zone of an open-plan floor, walled by nothing; a closed room of a
// workplace's bar, walled on all four sides and without windows.
enum class LabEnclosure : std::uint8_t { Home, Open, Boxed };

struct LabUnit {
    LabSpace kind{LabSpace::Studio};
    LabEnclosure enclosure{LabEnclosure::Home};
    // An open zone: which of its sides stand on an outside wall (1 the -x
    // side, 2 +x, 4 -z, 8 +z).
    std::uint8_t facade{};
    // A hall's clear height (0: one storey).
    float height{};
    // The open zone before the core on a ground floor: a lobby's or a
    // foyer's counter stands in it.
    bool main{false};
    LabRect rect;  // Between the lines of its walls.
    std::uint32_t bays{1};
    float doorX{};          // The middle of its door.
    bool doorOnPlusZ{};     // Its door is in its +z wall (else its -z wall).
    bool windowsOnPlusZ{};  // Its outside wall, with the windows, is on +z.
    // A home turned a quarter: it opens on a corridor along z, so x and z
    // swap in the three above (doorX is its door's z, doorOnPlusZ puts the
    // door in its +x wall, windowsOnPlusZ the windows in its +x wall).
    bool turned{false};
    std::vector<LabRoom> rooms;
    std::vector<LabWall> walls;
    // An office zone cut into rooms: the block they fill, in the lot; ways
    // across the floor go round it.
    LabRect block{};
    std::vector<LabDoor> doors;
};

// A unit's frame: from its local u, v to lot x, z (a turned unit's u runs
// along z, its v along x; the names below are the unturned ones).
struct LabFrame {
    float x0{};
    float width{};
    float depth{};
    float doorZ{};
    float sv{1.0F};       // +1 when v runs toward +z.
    bool mirror{false};  // u runs toward -x.
    bool turned{false};
    [[nodiscard]] float X(float u) const { return mirror ? x0 + width - u : x0 + u; }
    [[nodiscard]] float Z(float v) const { return doorZ + (sv * v); }
    [[nodiscard]] LabRect World(const LabRect& local) const;
    [[nodiscard]] float DoorU(float doorX) const { return mirror ? x0 + width - doorX : doorX - x0; }
};
[[nodiscard]] LabFrame FrameOf(const LabUnit& unit);

struct LabFloorPlan {
    std::uint32_t floor{};
    LabRect inside;  // The floor inside its outside walls.
    // The corridor between the lines of its walls; none on deck access.
    bool corridor{false};
    float corridorZ0{};
    float corridorZ1{};
    // Where the corridor runs along x (both 0: the whole floor).
    float corridorX0{};
    float corridorX1{};
    // More corridors (a tower's ring round its core): one along x is walled
    // with doors like the corridor; one along z links two of them, between
    // walls its neighbours already have.
    std::vector<LabRect> halls;
    LabRect core;  // The stairs and lifts on this floor.
    // The x of every bay edge of the long faces, ends included (outside faces).
    std::vector<float> bayLines;
    std::vector<LabUnit> units;
};

struct LabInterior {
    std::uint32_t lifts{1};
    std::vector<LabFloorPlan> floors;
};

[[nodiscard]] bool HasInterior(LabStyle style);
// The interior of a building (its params after `Clamped`); no floors for
// styles without one.
[[nodiscard]] LabInterior PlanInterior(const KitParams& params);
// The interior of a workplace or venue, or of a tower of homes
// (LabInteriorWork.cpp): open plan, or homes along a corridor past the core.
[[nodiscard]] LabInterior PlanWorkInterior(const KitParams& params);
// Homes cut by PlanInterior's architect on one strip of a floor, from the
// corridor (its door side) to the windows, against the homes still wanted
// (studio to three bedrooms); for the towers of homes. False, and nothing
// cut, where the strip is too shallow for any home.
// Turned: the strip runs along z from a corridor beside it (doorOnPlusZ:
// the corridor is on its +x side), its homes turned.
bool CutHomes(const KitParams& params, LabFloorPlan& plan, const LabRect& strip, bool doorOnPlusZ, bool top,
              std::array<int, 4>& remaining, bool turned = false);
// The rooms and inner walls of a home of `kind` `width` by `depth` m, or
// of a dorm's shower room (LabInteriorHomes.cpp); false when its rooms do not
// fit. No room is much longer than it is wide: a deep flat gets a row of
// dining space and dressing rooms or studies, a wide one a second bathroom
// and a storeroom.
bool LayOutHome(LabSpace kind, float width, float depth, LabUnit& unit);
// The core's stair, the same on every floor: two flights of `flight`
// risers each band wide, up along +x from x0 against the core's wall (the
// band from z1) and back along -x beside it (from z2) to x0 again, a
// landing on the floor west of x0; flipped: against the +z wall, the second
// flight toward -z. flight 0: no stair.
struct Stair {
    int flight{0};
    float rise{};
    float run{};
    float band{};
    float x0{};
    float z1{};
    float z2{};
    bool flipped{false};
};
[[nodiscard]] Stair StairOf(const KitParams& p, const LabInterior& interior);
// The well left in a floor's slab for the stair coming up from the floor
// below (lot meters); empty where none comes up.
[[nodiscard]] LabRect StairWell(const KitParams& p, const LabInterior& interior, std::uint32_t floor);

}  // namespace mechapunk