#include "ConstructionRules.hpp"

#include "CityInternal.hpp"

#include <cstddef>

#include "mechapunk/sim/Construction.hpp"

namespace mechapunk::sim::construction {

[[nodiscard]] ApartmentClass HomeClassFor(std::uint32_t floor,
                                          std::uint32_t floors) noexcept {
    if (floor * 3 <= floors) {
        return ApartmentClass::Studio;
    }
    if (floor * 3 <= floors * 2) {
        return ApartmentClass::OneBedroom;
    }
    return ApartmentClass::TwoBedroom;
}

[[nodiscard]] std::uint32_t RentPercent(ApartmentClass kind) noexcept {
    switch (kind) {
        case ApartmentClass::OneBedroom: return 150;
        case ApartmentClass::TwoBedroom: return 240;
        default: return 100;
    }
}

[[nodiscard]] std::string_view HomeLabel(ApartmentClass kind) noexcept {
    switch (kind) {
        case ApartmentClass::Dorm: return "Dorm Room";
        case ApartmentClass::Studio: return "Studio";
        case ApartmentClass::OneBedroom: return "Flat";
        case ApartmentClass::TwoBedroom: return "Two-Bedroom Flat";
        default: return "Apartment";
    }
}

bool IsDormitorySite(const Building& building) noexcept {
    return building.kind == BuildingKind::Habitat &&
           building.name.starts_with(kDormitoryPrefix);
}

bool IsDorm(const RoomRef& apartment) noexcept {
    return apartment.room->apartmentClass == ApartmentClass::Dorm || apartment.building->style == BuildingStyle::Dorm ||
           IsDormitorySite(*apartment.building);
}

namespace {

// The dorm beds of the finished buildings.
std::int64_t DormBeds(const WorldState& state, const RoomIndex& rooms) {
    std::int64_t beds = 0;
    for (const RoomRef& apartment : rooms.RoomsOfKind(RoomKind::Apartment)) {
        if (apartment.room->apartmentClass == ApartmentClass::Dorm &&
            !IsUnderConstruction(state.projects, apartment.building->id)) {
            beds += apartment.room->capacity;
        }
    }
    return beds;
}

}  // namespace

// REQ-048
bool DormBedsShort(const WorldState& state, const RoomIndex& rooms) {
    const auto streak = static_cast<std::size_t>(state.settings.construction.streakNights);
    if (state.history.size() < streak) {
        return false;
    }
    const std::int64_t beds = DormBeds(state, rooms);
    if (beds == 0) {
        return false;
    }
    for (std::size_t day = state.history.size() - streak; day != state.history.size(); ++day) {
        const std::int64_t lived = state.history[day].residentsByClass.at(0);
        const std::int64_t free = beds > lived ? beds - lived : 0;
        if (free * 100 >= state.settings.construction.freeBedsPercent * beds) {
            return false;
        }
    }
    return true;
}

bool HomesShort(const WorldState& state, const RoomIndex& rooms) {
    std::int64_t market = 0;
    for (const RoomRef& apartment : rooms.RoomsOfKind(RoomKind::Apartment)) {
        // `None` and `Dorm` are not homes the market sells.
        market += static_cast<std::size_t>(apartment.room->apartmentClass) >= 2 ? 1 : 0;
    }
    const auto streak = static_cast<std::size_t>(state.settings.construction.streakNights);
    if (state.history.size() < streak) {
        return false;
    }
    for (std::size_t day = state.history.size() - streak; day != state.history.size(); ++day) {
        // `residentsByClass` starts at the dorm beds.
        std::int64_t wanting = 0;
        for (const std::int64_t residents : state.history[day].residentsByClass) {
            wanting += residents;
        }
        const std::int64_t vacant = market > wanting ? market - wanting : 0;
        if (wanting == 0 ||
            vacant * 100 >= state.settings.construction.marketVacancyPercent * std::max<std::int64_t>(market, 1)) {
            return false;
        }
    }
    return true;
}

bool JobsShort(const WorldState& state) {
    const auto streak = static_cast<std::size_t>(state.settings.construction.streakNights);
    if (state.history.size() < streak) {
        return false;
    }
    for (std::size_t day = state.history.size() - streak; day != state.history.size(); ++day) {
        const DailyStats& stats = state.history[day];
        if (stats.unemployed * 100 <= state.settings.construction.unemploymentPercent * stats.population) {
            return false;
        }
    }
    return true;
}

// REQ-321
bool GrowthStalled(const WorldState& state, const RoomIndex& rooms) {
    const auto streak = static_cast<std::size_t>(state.settings.construction.streakNights);
    if (state.settings.population.immigration == 0 || state.history.size() <= streak) {
        return false;
    }
    const DailyStats& last = state.history.back();
    const std::int64_t before = state.history[state.history.size() - 1 - streak].population;
    if ((last.population - before) * 100 >= 4 * before) {
        return false;
    }
    const std::int64_t beds = DormBeds(state, rooms);
    const std::int64_t free = beds - last.residentsByClass.at(0);
    return free > 0 && free * 100 >= state.settings.construction.freeBedsPercent * beds;
}

std::uint32_t LeastHabitatFloors(const WorldState& state, NodeId node) {
    const double centrality =
        CentralityOf(state.city, node) *
        city_build::Urbanity(static_cast<std::uint32_t>(state.robots.size()));
    return city_build::Lerp(static_cast<std::uint32_t>(state.settings.city.minFloors),
                            static_cast<std::uint32_t>(state.settings.city.minCentralFloors),
                            centrality) +
           1;
}

}  // namespace mechapunk::sim::construction
