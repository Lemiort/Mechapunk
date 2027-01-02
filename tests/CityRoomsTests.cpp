// The rooms inside a generated city's buildings, split out of CityTests.cpp
// to make room for its frontage test (task X, step X4): what every
// building's rooms hold - kinds, floors, capacities, shifts and the venue
// kinds a city shows - and the index that finds a room and its building.
// The buildings and their frontages are in CityTests.cpp; the homes a
// habitat's plan holds are in CityHomesTests.cpp; the workplaces are in
// CityWorkplacesTests.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}
}  // namespace

TEST(City, BuildingsHaveFloorsAndRooms) {
    const sim::City city = Generate(6, 300);
    std::set<sim::RoomKind> venueKinds;
    std::set<std::uint64_t> roomIds;
    for (const sim::Building& building : city.buildings) {
        ASSERT_FALSE(building.rooms.empty()) << building.name;
        // Metro depots are workplaces whose rooms are all crew rooms, by
        // design: they carry no building-level shift and their staff follow
        // room-kind rules, so the workplace checks below don't apply.
        const bool depot = building.kind == sim::BuildingKind::Workplace &&
            std::all_of(building.rooms.begin(), building.rooms.end(),
                        [](const sim::Room& room) {
                            return room.kind == sim::RoomKind::CrewRoom;
                        });
        for (const sim::Room& room : building.rooms) {
            EXPECT_TRUE(roomIds.insert(room.id.value).second);
            EXPECT_GT(room.id, building.id);
            EXPECT_LT(room.floor, building.floors) << room.name;
            // The shopfront units the stores did not take stand empty, as
            // `CloseUnit` leaves a closed venue's unit (task S5b): no
            // capacity, the unit behind it having none either.
            if (room.kind != sim::RoomKind::VacantStore) {
                EXPECT_GT(room.capacity, 0U) << room.name;
            }
            if (building.kind == sim::BuildingKind::Habitat) {
                // Stores on the ground floor, homes above - except a
                // dormitory's beds, which are homes on every floor the
                // ground floor included (task S5b): the lab's dorm cuts
                // DormRoom units below too.
                const bool bed =
                    room.kind == sim::RoomKind::Apartment &&
                    room.apartmentClass == sim::ApartmentClass::Dorm &&
                    building.name.starts_with("Dormitory");
                if (room.kind == sim::RoomKind::Apartment) {
                    if (!bed) {
                        EXPECT_GT(room.floor, 0U) << room.name;
                    }
                } else {
                    EXPECT_EQ(room.floor, 0U) << room.name;
                }
                if (sim::IsVenue(room.kind)) {
                    venueKinds.insert(room.kind);
                }
            } else if (depot) {
                EXPECT_EQ(room.kind, sim::RoomKind::CrewRoom);
            } else if (building.kind == sim::BuildingKind::Civic) {
                // REQ-323
                if (building.style == sim::BuildingStyle::CityHall && room.kind == sim::RoomKind::Customs) {
                    continue;
                }
                EXPECT_EQ(room.kind, building.style == sim::BuildingStyle::CentralStation ? sim::RoomKind::StationHall
                                     : building.style == sim::BuildingStyle::Square       ? sim::RoomKind::Square
                                                                                          : sim::RoomKind::CivicOffice)
                    << room.name;
            } else if (building.kind == sim::BuildingKind::Venue) {
                // A cinema's screens and a theater's auditorium (task S8c).
                EXPECT_TRUE(room.kind == sim::RoomKind::Cinema ||
                            room.kind == sim::RoomKind::Theater)
                    << room.name;
                venueKinds.insert(room.kind);
            } else if (building.style == sim::BuildingStyle::Mall) {
                // A mall's shop and kiosk units are venues (task Z, step Z3).
                EXPECT_TRUE(sim::IsVenue(room.kind)) << room.name;
                venueKinds.insert(room.kind);
            } else if (building.style == sim::BuildingStyle::Hospital && sim::IsWard(room.kind)) {
                venueKinds.insert(room.kind);  // REQ-369
            } else {
                EXPECT_EQ(room.kind, sim::RoomKind::Workspace);
            }
        }
        if (!depot && building.kind == sim::BuildingKind::Workplace) {
            EXPECT_GT(building.shift.wage, 0U) << building.name;
        }
    }
    // A city this size has every kind of venue.
    EXPECT_EQ(venueKinds.size(), sim::VenueKinds().size());
}

TEST(RoomIndex, FindsRoomsAndTheirBuildings) {
    const sim::City city = Generate(13, 80);
    const sim::RoomIndex index(city);
    const sim::Building& building = city.buildings.back();
    const sim::Room& room = building.rooms.back();
    const auto found = index.Find(room.id);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->room, &room);
    EXPECT_EQ(found->building, &building);
    EXPECT_FALSE(index.Find(building.id).has_value());
    EXPECT_FALSE(index.RoomsOfKind(sim::RoomKind::Apartment).empty());
}
