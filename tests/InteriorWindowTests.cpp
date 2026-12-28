// Which room a window pane shows (InteriorWindows.hpp).

#include <gtest/gtest.h>

#include "InteriorWindows.hpp"

namespace mechapunk {
namespace {

sim::Room RoomOf(sim::RoomKind kind, std::uint32_t floor,
                 sim::ApartmentClass apartment = sim::ApartmentClass::None) {
    return sim::Room{.kind = kind, .floor = floor, .apartmentClass = apartment};
}

TEST(InteriorWindows, RoomKindsLookLikeTheirRooms) {
    EXPECT_EQ(WindowRoomOfKind(sim::RoomKind::Apartment, sim::ApartmentClass::Dorm), WindowRoom::Dorm);
    EXPECT_EQ(WindowRoomOfKind(sim::RoomKind::Apartment, sim::ApartmentClass::Studio), WindowRoom::Home);
    EXPECT_EQ(WindowRoomOfKind(sim::RoomKind::Workspace, {}), WindowRoom::Office);
    EXPECT_EQ(WindowRoomOfKind(sim::RoomKind::Clinic, {}), WindowRoom::Shop);
    EXPECT_EQ(WindowRoomOfKind(sim::RoomKind::Bar, {}), WindowRoom::Leisure);
    EXPECT_EQ(WindowRoomOfKind(sim::RoomKind::VacantStore, {}), WindowRoom::Empty);
}

TEST(InteriorWindows, AFloorShowsWhatMostOfItsRoomsAre) {
    sim::Building building;
    building.rooms = {RoomOf(sim::RoomKind::Shop, 0), RoomOf(sim::RoomKind::Workspace, 1),
                      RoomOf(sim::RoomKind::Apartment, 1, sim::ApartmentClass::Studio),
                      RoomOf(sim::RoomKind::Workspace, 1), RoomOf(sim::RoomKind::VacantStore, 2),
                      RoomOf(sim::RoomKind::Bar, 2)};
    EXPECT_EQ(WindowRoomOf(building, 0), WindowRoom::Shop);
    EXPECT_EQ(WindowRoomOf(building, 1), WindowRoom::Office);
    // A tie goes to the first in WindowRoom's order; Empty comes last.
    EXPECT_EQ(WindowRoomOf(building, 2), WindowRoom::Leisure);
    // No room on the floor: an empty one.
    EXPECT_EQ(WindowRoomOf(building, 7), WindowRoom::Empty);
    // But offices in City Hall's towers, which have windows and no rooms. REQ-304
    building.style = sim::BuildingStyle::CityHall;
    EXPECT_EQ(WindowRoomOf(building, 7), WindowRoom::Office);
}

}  // namespace
}  // namespace mechapunk
