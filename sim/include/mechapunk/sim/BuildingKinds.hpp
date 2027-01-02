#pragma once

// The kinds of buildings, rooms and apartments, saved by name (Save.cpp).

#include <cstdint>
#include <string_view>

namespace mechapunk::sim {

// A venue building (task S8c) is neither: a cinema or a theater standing on
// its own lot, whose rooms are venues robots visit and work in.
// REQ-150
// REQ-304
// City Hall, the central station and the square are civic: they belong to City
// Hall and are never sold, let, closed or taken down (Centre.hpp).
enum class BuildingKind : std::uint8_t { Habitat, Workplace, Venue, Civic };

// How a building is built: the shape of each of its floors and its roof. The
// view draws the walls, the interiors and the robots' ways from the plates of
// the shape (app/Plates.hpp); the rooms a floor holds come off the architect's
// plan (task S5c). Saved with the building.
enum class BuildingStyle : std::uint8_t {
    Slab,        // A block off a core at one end, the same on every floor.
    Setback,     // The top third pulled in.
    Terraced,    // Stepping back band by band: terraces over the street.
    Gallery,     // A deck-access megablock: the corridor open on the street face.
    PointTower,  // A slim tower round a middle core, its top pulled in.
    Skyscraper,  // Podium, shaft and a narrowing crown, machine floors on the way.
    TwinTowers,  // Two shafts joined by a glass core and sky bridges.
    Shed,        // A low workshop under sawtooth roof lights.
    // The lab's venue styles, which a workplace type stands in (task S8b):
    // `StyleOf` never picks them, the type does.
    // REQ-152
    Mall,           // A sales hall of two to four floors.
    MiniMarket,     // A small corner shop.
    PoliceStation,  // Three floors of desks and cells.
    Hospital,       // Wards and treatment rooms.
    Warehouse,      // Pallet racking under a flat roof.
    Factory,        // Production lines under a ribbon of windows.
    Cinema,         // Screens under a foyer (task S8c; a venue building's).
    Theater,        // A stage and an auditorium (task S8c; a venue building's).
    // The civic centre's (REQ-304). The station and the square are drawn by
    // their own files: the building kit has no style for them (`HasKit`).
    CityHall,        // Two towers with a clock between them.
    CentralStation,  // An arched hall over the intercity platforms.
    Square,          // Paving, trees and benches; no building at all.
    // A dormitory: dorm rooms on every floor. Last on purpose - the view and
    // the statistics count the styles below by `static_cast` (task S5a);
    // `StyleOf` never picks it, dormitories set it where they are made.
    // REQ-125
    Dorm,
};

enum class RoomKind : std::uint8_t {
    Apartment,
    Workspace,
    // Venues robots visit after work; see Venues.hpp.
    Bar,
    Diner,
    ChargingBay,
    // Patients' rooms of a hospital, the only places that repair. REQ-369
    RepairWard,  // Outpatients: small repairs, hands and legs.
    Ward,        // Treatment: undoes wear, mends head and torso, fits new parts.
    Arcade,
    Shop,
    Clinic,       // Fits the part a robot brings, or one of its few. REQ-370
    BlackMarket,  // Used parts to take away, and quick patches, some dodgy.
    Cinema,       // A screen of a cinema building (task S8c).
    Theater,      // The auditorium of a theater building (task S8c).
    // A ground-floor unit standing empty: a venue that closed, or a
    // workspace given up, until someone opens it again.
    // REQ-129
    VacantStore,
    PoliceStation,
    CrewRoom,
    // The office of a building going up: the builders' job while the
    // project is up, a vacant unit once it is done (task D, step D3).
    SiteOffice,
    // Rooms of the civic centre (REQ-304): City Hall's desks, the hall
    // newcomers arrive in and the square itself.
    CivicOffice,
    StationHall,
    Square,
    // City Hall's counter for goods from abroad (REQ-323): clerks work at it,
    // and robots come to buy.
    Customs,
    // Where a courier company's robots wait for deliveries (REQ-325).
    CourierDepot,
};

// Classes of apartment, from a government dorm room to a whole floor. Each
// is bigger and dearer than the one before; a habitat floor holds
// apartments of one class.
enum class ApartmentClass : std::uint8_t {
    None,  // Not an apartment.
    Dorm,
    Studio,
    OneBedroom,
    TwoBedroom,
    Penthouse,
};

// "dorm room", "studio", "one-bedroom flat", ...
[[nodiscard]] std::string_view ApartmentClassName(ApartmentClass kind) noexcept;
// Robots an apartment sleeps: one a bedroom; dorm rooms and studios one.
[[nodiscard]] std::uint32_t Sleeps(ApartmentClass kind) noexcept;
// Floor area in square meters.
[[nodiscard]] std::uint32_t AreaOf(ApartmentClass kind) noexcept;

}  // namespace mechapunk::sim
