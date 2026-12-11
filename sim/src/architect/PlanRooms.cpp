// A habitat's rooms read off the architect's plan (task S5b) and a
// workplace's (S5c). See PlanRooms.hpp.

#include "mechapunk/sim/architect/PlanRooms.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <utility>

namespace mechapunk {
namespace {

// The plates of every floor, verbatim from the simulation's BuildingForm.cpp
// (task R, step R1), a file-local copy as `app/Plates.cpp` keeps: `HomesOfFloor`
// caps the homes at the frames the view draws, and a room the view cannot draw
// has no way for its robot (task S5c, decision 1). The copy stays until S6c,
// when the view's plate-drawn frames go with it.

// Sides of a floor, in the order of FloorPlate::bays.
constexpr std::size_t kEastFront = 0;
constexpr std::size_t kEastBack = 1;
constexpr std::size_t kWestFront = 2;
constexpr std::size_t kWestBack = 3;
constexpr std::size_t kPlateSides = 4;

using Bays = std::array<std::uint8_t, kPlateSides>;

struct FloorPlate {
    // Bays along each side of the corridor: [east front, east back, west
    // front, west back]. A west core has only the east arm.
    std::array<std::uint8_t, kPlateSides> bays{};
    // A floor of machines: plant, tanks and louvres, no rooms.
    bool plant{false};
    // The core pulled in from both faces (twin towers above their podium).
    bool slimCore{false};
};

enum class CorePlace : std::uint8_t { West, Middle };

// A number from the id and a salt, the same on every machine, for the choices
// a style leaves open (how many floors a band has, which way a setback goes).
std::uint32_t Mix(sim::EntityId id, std::uint32_t salt) noexcept {
    std::uint64_t hash = (id.value + 1) * 0x9E3779B97F4A7C15ULL;
    hash ^= static_cast<std::uint64_t>(salt) * 0xC2B2AE3D27D4EB4FULL;
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

CorePlace CoreOf(sim::BuildingStyle style) noexcept {
    switch (style) {
        case sim::BuildingStyle::PointTower:
        case sim::BuildingStyle::Skyscraper:
        case sim::BuildingStyle::TwinTowers:
            return CorePlace::Middle;
        default:
            return CorePlace::West;
    }
}

FloorPlate Shape(sim::BuildingKind kind, sim::BuildingStyle style,
                 sim::EntityId id, std::uint32_t floors,
                 std::uint32_t floor) noexcept {
    const bool middle = CoreOf(style) == CorePlace::Middle;
    const FloorPlate whole{.bays = middle ? Bays{3, 3, 3, 3} : Bays{6, 6, 0, 0}};
    if (floor == 0 || floor >= floors) {
        return whole;
    }
    const bool habitat = kind == sim::BuildingKind::Habitat;
    // Floors above the ground floor, and this one's place among them.
    const std::uint32_t upper = floors - 1;
    const std::uint32_t level = floor - 1;
    switch (style) {
        case sim::BuildingStyle::Slab:
        case sim::BuildingStyle::Shed:
        case sim::BuildingStyle::Dorm:
        // The venue styles (task S8b) stand as plain boxes: the same plate on
        // every floor.
        case sim::BuildingStyle::Mall:
        case sim::BuildingStyle::MiniMarket:
        case sim::BuildingStyle::PoliceStation:
        case sim::BuildingStyle::Hospital:
        case sim::BuildingStyle::Warehouse:
        case sim::BuildingStyle::Factory:
        case sim::BuildingStyle::Cinema:
        case sim::BuildingStyle::Theater:
            return whole;
        case sim::BuildingStyle::Setback: {
            const std::uint32_t top = std::max(1U, floors / 3);
            if (floor + top < floors) {
                return whole;
            }
            // Homes may keep their back wing whole and step only the street
            // face back; offices pull the east end in.
            return {.bays = habitat && Mix(id, 1) % 2 == 0 ? Bays{3, 6, 0, 0}
                                                           : Bays{4, 4, 0, 0}};
        }
        case sim::BuildingStyle::Terraced: {
            // Four bands, each a bay shorter on the street side.
            const auto band = static_cast<std::uint8_t>((level * 4) / upper);
            const auto front = static_cast<std::uint8_t>(6 - band);
            return {.bays = Bays{front, habitat ? std::uint8_t{6} : front, 0, 0}};
        }
        case sim::BuildingStyle::Gallery:
            return {.bays = Bays{0, 6, 0, 0}};
        case sim::BuildingStyle::PointTower: {
            const std::uint32_t crown = floors >= 10 ? 2 : 1;
            return floor + crown >= floors ? FloorPlate{.bays = Bays{2, 2, 2, 2}} : whole;
        }
        case sim::BuildingStyle::Skyscraper: {
            if (floor <= 2) {
                return whole;
            }
            // Whole to three fifths of the height, then a bay shorter each way
            // to seventeen twentieths, then a crown of one bay a side.
            FloorPlate plate{.bays = floor * 20 < floors * 12   ? Bays{3, 3, 3, 3}
                                     : floor * 20 < floors * 17 ? Bays{2, 2, 2, 2}
                                                                : Bays{1, 1, 1, 1}};
            // A floor of machines every twelfth, never among the top three.
            plate.plant = floor % 12 == 11 && floor + 3 < floors;
            return plate;
        }
        case sim::BuildingStyle::TwinTowers: {
            if (floor <= 1) {
                return whole;
            }
            FloorPlate plate = whole;
            // A sky bridge every eighth floor: the core runs out to both faces.
            plate.slimCore = floor % 8 != 7;
            return plate;
        }
    }
    return whole;
}

FloorPlate PlateOf(sim::BuildingKind kind, sim::BuildingStyle style,
                   sim::EntityId id, std::uint32_t floors,
                   std::uint32_t floor) noexcept {
    FloorPlate plate = Shape(kind, style, id, floors, floor);
    if (kind == sim::BuildingKind::Workplace) {
        // An arm of two sides of different lengths becomes the shorter.
        for (std::size_t side = 0; side < kPlateSides; side += 2) {
            std::uint8_t& front = plate.bays.at(side);
            std::uint8_t& back = plate.bays.at(side + 1);
            if (front != 0 && back != 0) {
                front = back = std::min(front, back);
            }
        }
    }
    return plate;
}

FloorPlate PlateOf(const sim::Building& building, std::uint32_t floor) noexcept {
    return PlateOf(building.kind, building.style, building.id, building.floors, floor);
}

// Bays of arm 0 (east) or 1 (west): the longer of its two sides.
std::uint32_t ArmBays(const FloorPlate& plate, std::uint32_t arm) noexcept {
    const std::size_t side = arm == 0 ? kEastFront : kWestFront;
    return std::max(plate.bays.at(side), plate.bays.at(side + 1));
}

// Bays one home of a class takes along the corridor: a dorm room 1, a studio
// 2, a one-bedroom flat 3, a two-bedroom flat 6; a penthouse is the whole
// floor (0 here).
std::uint32_t BaysOf(sim::ApartmentClass kind) noexcept {
    switch (kind) {
        case sim::ApartmentClass::Dorm: return 1;
        case sim::ApartmentClass::Studio: return 2;
        case sim::ApartmentClass::OneBedroom: return 3;
        case sim::ApartmentClass::TwoBedroom: return 6;
        default: return 0;
    }
}

// Homes of a class the floor holds: whole homes on each side, none of a class
// that fits no side; one penthouse on a floor of 4 bays or more. None on a
// plant floor.
std::uint32_t HomesOn(const FloorPlate& plate, sim::ApartmentClass kind) noexcept {
    if (plate.plant || kind == sim::ApartmentClass::None) {
        return 0;
    }
    std::uint32_t total = 0;
    for (const std::uint8_t bays : plate.bays) {
        total += bays;
    }
    if (kind == sim::ApartmentClass::Penthouse) {
        return total >= 4 ? 1 : 0;
    }
    std::uint32_t homes = 0;
    for (const std::uint8_t bays : plate.bays) {
        homes += bays / BaysOf(kind);
    }
    return homes;
}

// The workspaces a floor holds: two in an arm of five bays or more, one in a
// shorter one, none in an empty one; none at all on a plant floor. The view
// draws a room in a frame of one of these, so a workspace past the count
// would stand in no frame and its robots would have no way out (task S5c,
// the cap `HomesOfFloor` keeps, for the workplaces' rooms).
std::uint32_t WorkspacesOn(const FloorPlate& plate) noexcept {
    if (plate.plant) {
        return 0;
    }
    std::uint32_t count = 0;
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        const std::uint32_t bays = ArmBays(plate, arm);
        count += bays >= 5 ? 2 : (bays >= 1 ? 1 : 0);
    }
    return count;
}

}  // namespace

std::string_view HomeLabelOf(sim::ApartmentClass kind) noexcept {
    switch (kind) {
        case sim::ApartmentClass::Dorm: return "Dorm Room";
        case sim::ApartmentClass::Studio: return "Studio";
        case sim::ApartmentClass::OneBedroom: return "Flat";
        case sim::ApartmentClass::TwoBedroom: return "Two-Bedroom Flat";
        case sim::ApartmentClass::Penthouse: return "Penthouse";
        default: return "Apartment";
    }
}

sim::ApartmentClass ClassOf(LabSpace space) noexcept {
    switch (space) {
        case LabSpace::DormRoom: return sim::ApartmentClass::Dorm;
        case LabSpace::Studio: return sim::ApartmentClass::Studio;
        case LabSpace::OneBed: return sim::ApartmentClass::OneBedroom;
        case LabSpace::TwoBed: return sim::ApartmentClass::TwoBedroom;
        case LabSpace::ThreeBed: return sim::ApartmentClass::Penthouse;
        default: return sim::ApartmentClass::None;
    }
}

LabStyle HabitatInteriorStyle(const sim::Building& building) {
    using enum sim::BuildingStyle;
    // A dormitory's floors are dorm rooms, so the plan is read as the lab's
    // dorm. A skyscraper's lab interior is offices - no homes at all - so the
    // point tower's interior, which cuts homes, is read instead; the building
    // keeps its own style for the lot and the view (only this read changes).
    if (building.style == Dorm) {
        return LabStyle::Dorm;
    }
    if (building.style == Skyscraper) {
        return LabStyle::PointTower;
    }
    return PlanStyleOf(building);
}

KitParams HabitatPlanParams(const sim::Building& building,
                            const std::array<std::uint16_t, 4>& demand) {
    KitParams params = PlanParamsOf(building);
    params.style = HabitatInteriorStyle(building);
    params.demand = demand;
    return Clamped(params);
}

namespace {

// The rent of a home of `kind` on `floor`: a dorm room is the government's
// `dormRent` plus a little by height; the market's classes are the base rent
// over the floor, by the class's share of it - the formulas generation and
// construction use today.
std::uint32_t RentPercentOf(sim::ApartmentClass kind) noexcept {
    switch (kind) {
        case sim::ApartmentClass::OneBedroom: return 150;
        case sim::ApartmentClass::TwoBedroom: return 240;
        case sim::ApartmentClass::Penthouse: return 600;
        default: return 100;
    }
}

}  // namespace

std::vector<std::pair<std::size_t, sim::ApartmentClass>> HomesOfFloor(
    const sim::Building& building, const LabFloorPlan& plan, std::uint32_t floor) {
    // The homes of the floor, in plan order, to count them and name the rooms
    // the way a floor's homes have always been named.
    std::vector<std::pair<std::size_t, sim::ApartmentClass>> homes;
    for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
        const sim::ApartmentClass kind = ClassOf(plan.units[unit].kind);
        if (kind == sim::ApartmentClass::None) {
            continue;
        }
        if (kind != sim::ApartmentClass::Dorm && floor == 0) {
            continue;  // The ground floor holds the shopfront, not homes.
        }
        homes.emplace_back(unit, kind);
    }
    if (homes.empty()) {
        return homes;
    }
    // Only as many homes as the view draws frames for (task S5b): a home past
    // them would stand in no frame, and a room the view cannot draw has no
    // way for its robot. The ground floor is drawn store by store - one frame
    // per bay of the two arms, and every shop unit of the plan stands in one
    // as a store or an empty unit; a home floor is drawn one class per floor -
    // `HomesOn` gives its frames for the class of the floor's first home.
    const FloorPlate plate = PlateOf(building, floor);
    std::uint32_t capacity = 0;
    if (floor == 0) {
        std::uint32_t shops = 0;
        for (const LabUnit& unit : plan.units) {
            shops += IsShop(unit.kind) ? 1U : 0U;
        }
        const std::uint32_t frames = ArmBays(plate, 0) + ArmBays(plate, 1);
        capacity = frames > shops ? frames - shops : 0U;
    } else {
        capacity = HomesOn(plate, homes.front().second);
    }
    if (homes.size() > capacity) {
        homes.resize(capacity);
    }
    return homes;
}

void RoomsOfPlan(const sim::Building& building, const LabInterior& interior,
                 std::uint32_t baseRent, std::uint32_t dormRent,
                 sim::EntityIdAllocator& ids, std::vector<sim::Room>& rooms,
                 std::vector<std::uint32_t>& shopUnits) {
    for (std::size_t index = 0; index < interior.floors.size(); ++index) {
        const std::uint32_t floor = static_cast<std::uint32_t>(index);
        const LabFloorPlan& plan = interior.floors[index];
        const std::vector<std::pair<std::size_t, sim::ApartmentClass>> homes =
            HomesOfFloor(building, plan, floor);
        if (floor == 0) {
            for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
                if (IsShop(plan.units[unit].kind)) {
                    shopUnits.push_back(static_cast<std::uint32_t>(unit));
                }
            }
        }
        std::uint32_t named = 0;
        for (const auto& [unit, kind] : homes) {
            ++named;
            rooms.push_back(
                {.id = ids.Allocate(),
                 .name = homes.size() == 1
                             ? std::format("{} {}", HomeLabelOf(kind), floor)
                             : std::format("{} {}-{:02}", HomeLabelOf(kind), floor, named),
                 .kind = sim::RoomKind::Apartment,
                 .floor = floor,
                 .capacity = sim::Sleeps(kind),
                 .rent = (kind == sim::ApartmentClass::Dorm
                              ? dormRent + (floor / 4)
                              : (baseRent + floor) * RentPercentOf(kind) / 100),
                 .apartmentClass = kind,
                 .unit = static_cast<std::uint32_t>(unit)});
        }
    }
}

std::vector<std::size_t> WorkspaceZonesOfFloor(const LabFloorPlan& plan) {
    // The open zones of the floor, in plan order: the places a workplace
    // works in (task S5c). Meeting rooms, restrooms, stock and plant are
    // closed rooms or not workplaces, and `IsWorkspaceZone` leaves them out.
    std::vector<std::size_t> zones;
    for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
        const LabUnit& space = plan.units[unit];
        if (IsWorkspaceZone(space.kind) && space.enclosure == LabEnclosure::Open) {
            zones.push_back(unit);
        }
    }
    return zones;
}

std::uint32_t WorkspacesOnFloor(const sim::Building& building,
                                std::uint32_t floor) noexcept {
    return WorkspacesOn(PlateOf(building, floor));
}

std::vector<std::size_t> WorkspaceRoomsOfFloor(const sim::Building& building,
                                               const LabFloorPlan& plan) {
    // The open zones of the floor that become rooms (task S5c): the plan's
    // list cut to the frames the view draws - a zone past them would stand
    // in no frame and its robots would have no way out. Generation places
    // its rooms from this list and the construction raise reads the same,
    // and the height search sums these zones' capacities, so the reads
    // agree on what a floor holds.
    std::vector<std::size_t> zones = WorkspaceZonesOfFloor(plan);
    // A venue's mass may stand past the building's floors (a factory's roof
    // hall): a room there would stand on no floor of the building (task S8b).
    if (plan.floor >= building.floors) {
        return {};
    }
    const std::uint32_t frames = WorkspacesOnFloor(building, plan.floor);
    if (zones.size() > frames) {
        zones.resize(frames);
    }
    return zones;
}

std::uint32_t WorkspaceCapacity(const LabUnit& zone, std::uint32_t deskArea) {
    // The zone's area over the desk area, in whole places: 2 to 40 however
    // small the zone or generous the setting.
    const double area = static_cast<double>(zone.rect.Width()) *
                        static_cast<double>(zone.rect.Depth());
    const double places = area / static_cast<double>(deskArea);
    return static_cast<std::uint32_t>(std::clamp(
        static_cast<double>(std::lround(places)), 2.0, 40.0));
}

KitParams WorkplacePlanParams(const sim::Building& building) {
    // The building's own lot and style, at its height - then the floors
    // forced back: `Clamped` brings them inside the lab's office rule, but
    // the game's styles stand taller than that (a 45-floor point tower) and
    // the plan is parametric in floors, the dorm-style override's pattern
    // (`HabitatPlanParams`).
    KitParams params = PlanParamsOf(building);
    params.floors = std::max(1U, building.floors);
    params = Clamped(params);
    params.floors = std::max(1U, building.floors);
    return params;
}

std::uint32_t WorkplaceJobsEstimate(std::uint32_t floors, std::uint32_t deskArea) {
    // A fixed-seed office tower at the height summed over its open zones:
    // the jobs a new workplace will have, read off the same plan generation
    // and construction read (task S5c, decision 8). The building is a probe
    // - a plain one for the plan alone - so no draw and no state moves.
    sim::Building probe{.id = sim::EntityId{1},
                        .name = "Workplace",
                        .kind = sim::BuildingKind::Workplace,
                        .floors = std::max(1U, floors),
                        .style = sim::BuildingStyle::Slab};
    const LabInterior interior = PlanInterior(WorkplacePlanParams(probe));
    std::uint32_t jobs = 0;
    for (const LabFloorPlan& plan : interior.floors) {
        for (const std::size_t zone : WorkspaceZonesOfFloor(plan)) {
            jobs += WorkspaceCapacity(plan.units[zone], deskArea);
        }
    }
    return jobs;
}

}  // namespace mechapunk
