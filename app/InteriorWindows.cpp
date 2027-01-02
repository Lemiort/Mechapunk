// Which room a window shows. See InteriorWindows.hpp.

#include "InteriorWindows.hpp"

#include <array>

namespace mechapunk {

WindowRoom WindowRoomOfKind(sim::RoomKind kind, sim::ApartmentClass apartment) {
    using sim::RoomKind;
    switch (kind) {
        case RoomKind::Apartment:
            return apartment == sim::ApartmentClass::Dorm ? WindowRoom::Dorm : WindowRoom::Home;
        case RoomKind::Workspace:
        case RoomKind::PoliceStation:
        case RoomKind::CrewRoom:
        case RoomKind::SiteOffice:
        case RoomKind::CivicOffice:
        case RoomKind::Customs:
        case RoomKind::CourierDepot:
        case RoomKind::RepairWard:  // A hospital is lit alike all over.
        case RoomKind::Ward:
            return WindowRoom::Office;
        case RoomKind::Shop:
        case RoomKind::Clinic:
        case RoomKind::BlackMarket:
            return WindowRoom::Shop;
        case RoomKind::Bar:
        case RoomKind::Diner:
        case RoomKind::ChargingBay:
        case RoomKind::Arcade:
        case RoomKind::Cinema:
        case RoomKind::Theater:
            return WindowRoom::Leisure;
        case RoomKind::VacantStore:
        case RoomKind::StationHall:
        case RoomKind::Square:
            return WindowRoom::Empty;
    }
    return WindowRoom::Empty;
}

WindowRoom WindowRoomOf(const sim::Building& building, std::uint32_t floor) {
    std::array<std::uint32_t, kWindowRooms> counts{};
    for (const sim::Room& room : building.rooms) {
        if (room.floor == floor) {
            ++counts.at(static_cast<std::size_t>(WindowRoomOfKind(room.kind, room.apartmentClass)));
        }
    }
    std::size_t best = static_cast<std::size_t>(WindowRoom::Empty);
    for (std::size_t index = 0; index < kWindowRooms; ++index) {
        if (counts.at(index) > counts.at(best) || (counts.at(index) == counts.at(best) && counts.at(index) > 0 && index < best)) {
            best = index;
        }
    }
    // City Hall's towers have windows but no floors of the city in them. REQ-304
    if (best == static_cast<std::size_t>(WindowRoom::Empty) && building.style == sim::BuildingStyle::CityHall) {
        return WindowRoom::Office;
    }
    return static_cast<WindowRoom>(best);
}

}  // namespace mechapunk
