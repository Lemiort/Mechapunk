// A habitat's rooms read off the architect's plan (task S5b). See
// PlanRooms.hpp.

#include "mechapunk/sim/architect/PlanRooms.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include "mechapunk/sim/BuildingForm.hpp"

namespace mechapunk {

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
    const sim::FloorPlate plate = sim::PlateOf(building, floor);
    std::uint32_t capacity = 0;
    if (floor == 0) {
        std::uint32_t shops = 0;
        for (const LabUnit& unit : plan.units) {
            shops += IsShop(unit.kind) ? 1U : 0U;
        }
        const std::uint32_t frames = sim::ArmBays(plate, 0) + sim::ArmBays(plate, 1);
        capacity = frames > shops ? frames - shops : 0U;
    } else {
        capacity = sim::HomesOn(plate, homes.front().second);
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

}  // namespace mechapunk
