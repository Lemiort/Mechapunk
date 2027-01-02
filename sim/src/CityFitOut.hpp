#pragma once

// The rooms of the buildings that are not homes, read off their plans: the
// workspaces of a workplace, the stores of a mall, the halls of a cinema or a
// theater. Generation fits a building out with them as it makes it, and a
// construction site on its last night (ConstructionVenues.cpp).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"

namespace mechapunk::sim::city_build {

// Store kinds in the order habitats get them, the ones robots cannot do
// without first, so even a small city can charge its robots.
inline constexpr std::array kStoreOrder{
    RoomKind::ChargingBay, RoomKind::Diner, RoomKind::Bar,
    RoomKind::Arcade,      RoomKind::Shop,  RoomKind::BlackMarket};

// Puts the workspaces on the plan's open zones (task S5c): one room per
// zone, in plan order, of the zone's capacity - and only as many zones per
// floor as the view draws frames for (`WorkspaceRoomsOfFloor`). The search
// that set the height summed the same read to at least the jobs, so the
// rooms together cover what generation asked.
void PlaceWorkspaces(Building& building, std::string_view workspace,
                     EntityIdAllocator& ids, std::uint32_t deskArea);

// The robots a hospital bed serves: at two or three turns a day it is busy and
// not overrun.
// REQ-369
inline constexpr std::uint32_t kResidentsPerBed = 7;

// What each of a hospital's `count` rooms is for: five in seven are patients'
// wards, every third of them for outpatients and the others for treatment, at
// least one of each; the rest are workspaces.
// REQ-369
[[nodiscard]] std::vector<RoomKind> HospitalRooms(std::size_t count);

// Turns a hospital's workspaces into what `HospitalRooms` says.
void PlaceWards(Building& building);

// The name of the ward in the building's room `number`, counted from 1.
[[nodiscard]] std::string WardName(RoomKind kind, std::size_t number);

// A place for a store in a mall: every shop unit of its plan and every kiosk of
// its food court (task Z, step Z3), the kinds taken in `kStoreOrder` from a
// place the building's id picks, so the malls of a city differ.
// REQ-176
struct MallStore {
    std::uint32_t floor{};
    std::uint32_t unit{};
    RoomKind kind{};
    // The guests a supermarket has room for; 0 for any other store.
    // REQ-336
    std::uint32_t places{};
};
[[nodiscard]] std::vector<MallStore> MallStoresOf(const Building& building);

// The guests the mall's supermarket has room for, if `room` is it.
// REQ-336
[[nodiscard]] std::optional<std::uint32_t> SupermarketPlaces(const Building& building, const Room& room);

// Opens them all, each named and sized by a draw within its kind's rules, as a
// habitat's shopfront stores are.
void PlaceMallStores(Building& building, Pcg32& random, EntityIdAllocator& ids);

// The halls of a venue building of `kind`: a cinema's screens, a theater's
// auditorium (the stage behind it is scenery nobody visits), each in the plan
// unit it stands in, seating one guest for every ten square meters of it within
// the kind's capacities.
// REQ-253
[[nodiscard]] std::vector<Room> VenueHallsOf(const Building& building, RoomKind kind,
                                             EntityIdAllocator& ids);

}  // namespace mechapunk::sim::city_build
