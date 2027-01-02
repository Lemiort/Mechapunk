#include "mechapunk/sim/Venues.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"

namespace mechapunk::sim {

namespace {
constexpr std::uint32_t Hour(std::uint32_t hour) { return hour * 60; }

constexpr VenueRules kBar{.label = "bar",
                          .opensAt = Hour(17),
                          .closesAt = Hour(3),
                          .price = 15,
                          .effects = {.charge = -4, .condition = 0,
                                      .social = 25, .fun = 12},
                          .socialPerGuest = 2,
                          .socialGuestCap = 16,
                          .minVisitMinutes = 60,
                          .maxVisitMinutes = 150,
                          .minCapacity = 12,
                          .maxCapacity = 30,
    .staff = {.shiftStarts = {Hour(17)}, .shifts = 1, .lengthMinutes = 540, .wage = 100, .guestsPerWorker = 12}};
// Noodle diners never close, so night-shift workers have company too.
constexpr VenueRules kDiner{.label = "noodle diner",
                            .opensAt = 0,
                            .closesAt = 0,
                            .price = 8,
                            .effects = {.charge = 6, .condition = 0,
                                        .social = 20, .fun = 6},
                            .socialPerGuest = 1,
                            .socialGuestCap = 8,
                            .minVisitMinutes = 30,
                            .maxVisitMinutes = 70,
                            .minCapacity = 8,
                            .maxCapacity = 20,
    .staff = {.shiftStarts = {Hour(6), Hour(14), Hour(22)}, .shifts = 3, .lengthMinutes = 480, .wage = 90, .guestsPerWorker = 10}};
constexpr VenueRules kChargingBay{.label = "charging bay",
                                  .opensAt = 0,
                                  .closesAt = 0,
                                  .price = 6,
                                  .effects = {.charge = 90, .condition = 0,
                                              .social = 2, .fun = 0},
                                  .socialPerGuest = 0,
                                  .socialGuestCap = 0,
                                  .minVisitMinutes = 30,
                                  .maxVisitMinutes = 80,
                                  .minCapacity = 6,
                                  .maxCapacity = 16,
    .staff = {.shiftStarts = {Hour(6), Hour(14), Hour(22)}, .shifts = 3, .lengthMinutes = 480, .wage = 85, .guestsPerWorker = 16}};
// A hospital never closes. REQ-369
constexpr VenueRules kRepairWard{.label = "outpatient ward",
                                 .opensAt = 0,
                                 .closesAt = 0,
                                 .price = 30,
                                 .effects = {.charge = 0, .condition = 70,
                                             .social = 3, .fun = 0},
                                 .socialPerGuest = 0,
                                 .socialGuestCap = 0,
                                 .minVisitMinutes = 30,
                                 .maxVisitMinutes = 60,
                                 .minCapacity = 6,
                                 .maxCapacity = 12,
    .staff = {.shiftStarts = {Hour(6), Hour(14), Hour(22)}, .shifts = 3, .lengthMinutes = 480, .wage = 110, .guestsPerWorker = 10}};
constexpr VenueRules kArcade{.label = "arcade",
                             .opensAt = Hour(10),
                             .closesAt = Hour(4),
                             .price = 8,
                             .effects = {.charge = -6, .condition = 0,
                                         .social = 8, .fun = 35},
                             .socialPerGuest = 1,
                             .socialGuestCap = 6,
                             .minVisitMinutes = 45,
                             .maxVisitMinutes = 120,
                             .minCapacity = 12,
                             .maxCapacity = 26,
    .staff = {.shiftStarts = {Hour(10), Hour(18)}, .shifts = 2, .lengthMinutes = 480, .wage = 90, .guestsPerWorker = 14}};
constexpr VenueRules kShop{.label = "parts shop",
                           .opensAt = Hour(9),
                           .closesAt = Hour(21),
                           .price = 20,
                           .effects = {.charge = 0, .condition = 8,
                                       .social = 4, .fun = 15},
                           .socialPerGuest = 0,
                           .socialGuestCap = 0,
                           .minVisitMinutes = 20,
                           .maxVisitMinutes = 50,
                           .minCapacity = 6,
                           .maxCapacity = 14,
    .staff = {.shiftStarts = {Hour(9), Hour(13)}, .shifts = 2, .lengthMinutes = 480, .wage = 95, .guestsPerWorker = 10}};

constexpr VenueRules kWard{.label = "treatment ward",
                           .opensAt = 0,
                           .closesAt = 0,
                           .price = 100,
                           .effects = {.charge = 0, .condition = 150,
                                       .social = 2, .fun = -2},
                           .socialPerGuest = 0,
                           .socialGuestCap = 0,
                           .minVisitMinutes = 60,
                           .maxVisitMinutes = 120,
                           .minCapacity = 6,
                           .maxCapacity = 40,
    .staff = {.shiftStarts = {Hour(6), Hour(14), Hour(22)}, .shifts = 3, .lengthMinutes = 480, .wage = 140, .guestsPerWorker = 8}};
// The price is the fee for fitting a part. REQ-370
constexpr VenueRules kClinic{.label = "parts clinic",
                             .opensAt = Hour(8),
                             .closesAt = Hour(20),
                             .price = 40,
                             .effects = {.charge = 0, .condition = 0,
                                         .social = 2, .fun = -2},
                             .socialPerGuest = 0,
                             .socialGuestCap = 0,
                             .minVisitMinutes = 30,
                             .maxVisitMinutes = 60,
                             .minCapacity = 6,
                             .maxCapacity = 12,
    .staff = {.shiftStarts = {Hour(8)}, .shifts = 1, .lengthMinutes = 720, .wage = 140, .guestsPerWorker = 12}};
constexpr VenueRules kBlackMarket{.label = "black market",
                                  .opensAt = Hour(22),
                                  .closesAt = Hour(5),
                                  .price = 12,
                                  .effects = {.charge = 0, .condition = 40,
                                              .social = 6, .fun = 20},
                                  .socialPerGuest = 1,
                                  .socialGuestCap = 6,
                                  .minVisitMinutes = 20,
                                  .maxVisitMinutes = 60,
                                  .minCapacity = 6,
                                  .maxCapacity = 14,
    .staff = {.shiftStarts = {Hour(22)}, .shifts = 1, .lengthMinutes = 420, .wage = 110, .guestsPerWorker = 10}};

// The cinema and the theater (task S8c) stand in venue buildings of their
// own, never in a habitat's shopfront. Seats are a screen's or an
// auditorium's; the staff are the projectionist and ushers, the crew.
// REQ-150
constexpr VenueRules kCinema{.label = "cinema",
                             .opensAt = Hour(12),
                             .closesAt = Hour(2),
                             .price = 12,
                             .effects = {.charge = -2, .condition = 0,
                                         .social = 10, .fun = 30},
                             .socialPerGuest = 1,
                             .socialGuestCap = 8,
                             .minVisitMinutes = 90,
                             .maxVisitMinutes = 150,
                             .minCapacity = 20,
                             .maxCapacity = 60,
    .staff = {.shiftStarts = {Hour(12), Hour(18)}, .shifts = 2, .lengthMinutes = 480, .wage = 95, .guestsPerWorker = 20}};
constexpr VenueRules kTheater{.label = "theater",
                              .opensAt = Hour(17),
                              .closesAt = Hour(1),
                              .price = 20,
                              .effects = {.charge = -2, .condition = 0,
                                          .social = 14, .fun = 40},
                              .socialPerGuest = 1,
                              .socialGuestCap = 10,
                              .minVisitMinutes = 120,
                              .maxVisitMinutes = 180,
                              .minCapacity = 30,
                              .maxCapacity = 80,
    .staff = {.shiftStarts = {Hour(17)}, .shifts = 1, .lengthMinutes = 480, .wage = 105, .guestsPerWorker = 20}};

// The central square: free, always open, better the more robots are there. A
// visit spans at least one change of needs, which come every half an hour.
// REQ-311
constexpr VenueRules kSquare{.label = "square",
                             .opensAt = 0,
                             .closesAt = 0,
                             .price = 0,
                             .effects = {.charge = 0, .condition = 0,
                                         .social = 18, .fun = 3},
                             .socialPerGuest = 1,
                             .socialGuestCap = 10,
                             .minVisitMinutes = 30,
                             .maxVisitMinutes = 90,
                             .minCapacity = kSquarePlaces,
                             .maxCapacity = kSquarePlaces,
                             .staff = {}};

// Customs keeps the hours of City Hall's clerks, who run it. A visit is free
// and pleases nobody: one comes for goods.
// REQ-323
constexpr VenueRules kCustoms{.label = "customs",
                              .opensAt = Hour(8),
                              .closesAt = Hour(16),
                              .price = 0,
                              .effects = {},
                              .socialPerGuest = 0,
                              .socialGuestCap = 0,
                              .minVisitMinutes = 10,
                              .maxVisitMinutes = 25,
                              .minCapacity = 1,
                              .maxCapacity = 12,
                              .staff = {}};

constexpr std::array kVenueKinds{RoomKind::Bar,         RoomKind::Diner,
                                 RoomKind::ChargingBay, RoomKind::RepairWard, RoomKind::Ward,
                                 RoomKind::Arcade,      RoomKind::Shop,
                                 RoomKind::Clinic,      RoomKind::BlackMarket,
                                 RoomKind::Cinema,      RoomKind::Theater};
constexpr std::array kPlacesToVisit = [] {
    std::array<RoomKind, kVenueKinds.size() + 2> places{};
    std::ranges::copy(kVenueKinds, places.begin());
    places[kVenueKinds.size()] = RoomKind::Square;
    places.back() = RoomKind::Customs;
    return places;
}();

constexpr std::array<std::string_view, 8> kBarNames{
    "The Rusty Diode", "Chrome Lounge",  "Byte & Brew",   "The Overclock",
    "Static Bar",      "The Cold Solder", "Last Reboot",  "Ion Tap"};
constexpr std::array<std::string_view, 6> kDinerNames{
    "Neon Wok",      "Ramen Relay",  "Synth Noodles",
    "Grease Trap",   "Pho Circuit",  "Midnight Broth"};
constexpr std::array<std::string_view, 5> kChargingNames{
    "Volt Station", "Juice Bay", "Amp Dock", "Live Wire", "Spark Lot"};
constexpr std::array<std::string_view, 5> kRepairNames{
    "Outpatients", "Servo Ward", "Joint Ward", "Quick Repairs",
    "Steady Hands"};
constexpr std::array<std::string_view, 4> kWardNames{
    "Chassis Ward", "Mercy Ward", "St. Solder's Ward", "Overhaul Ward"};
constexpr std::array<std::string_view, 5> kArcadeNames{
    "Pixel Den", "Glitch Arcade", "Retro Grid", "High Score", "Bit Pit"};
constexpr std::array<std::string_view, 5> kShopNames{
    "Parts Bazaar", "Chrome Goods", "Circuit Mart", "Spare Me",
    "Gear Exchange"};
constexpr std::array<std::string_view, 4> kClinicNames{
    "Fix-It Clinic", "Servo Surgeons", "Bolt & Patch", "Spare Limbs"};
constexpr std::array<std::string_view, 4> kBlackMarketNames{
    "The Back Door", "Grey Parts", "Under the Bridge", "No Questions"};
constexpr std::array<std::string_view, 4> kCinemaNames{
    "Lumen Multiplex", "The Flicker", "Cathode Cinema", "Reel Chrome"};
constexpr std::array<std::string_view, 4> kTheaterNames{
    "The Grand Circuit", "Proscenium 9", "The Neon Stage", "Old Gantry Theater"};

// Staff for rooms that are not venues: two officers or drivers per shift.
// Metro drivers are in from half an hour before the first train leaves the
// depot (05:00) until after the last is back in it (01:00 and a round trip);
// their shifts overlap by an hour, so the going crew drives on until the
// coming crew takes each train over (Metro::PlanDriverRun).
constexpr std::uint32_t kCrewOverlapMinutes = 60;
constexpr std::uint32_t kCrewFirstStart = Hour(4) + 30;
constexpr StaffRules kPoliceStaff{.shiftStarts = {Hour(6), Hour(14), Hour(22)},
                                  .shifts = 3,
                                  .lengthMinutes = 480,
                                  .wage = 120,
                                  .guestsPerWorker = 1};
constexpr StaffRules kCrewStaff{.shiftStarts = {kCrewFirstStart, kCrewFirstStart + 480 - kCrewOverlapMinutes,
                                                kCrewFirstStart + (2 * (480 - kCrewOverlapMinutes))},
                                .shifts = 3,
                                .lengthMinutes = 480,
                                .wage = 120,
                                .guestsPerWorker = 1};
// The builders of a site: one shift a day, the hours a site's workplace keeps
// (Construction.cpp's `kSiteShift`), and one builder for every place the office
// has, so the office's capacity is the crew the site asked for. A habitat's
// building carries no shift of its own, so these rules are what gives its
// office real hours.
constexpr StaffRules kSiteStaff{.shiftStarts = {Hour(7)},
                                .shifts = 1,
                                .lengthMinutes = 480,
                                .wage = 100,
                                .guestsPerWorker = 1};
// Couriers: one shift a day, a place for each. What they carry at its end they
// still bring (TradeCouriers.cpp).
// REQ-325
constexpr StaffRules kCourierStaff{.shiftStarts = {Hour(7)},
                                   .shifts = 1,
                                   .lengthMinutes = 600,
                                   .wage = 100,
                                   .guestsPerWorker = 1};
}  // namespace

const VenueRules* FindVenueRules(RoomKind kind) noexcept {
    switch (kind) {
        case RoomKind::Bar:
            return &kBar;
        case RoomKind::Diner:
            return &kDiner;
        case RoomKind::ChargingBay:
            return &kChargingBay;
        case RoomKind::RepairWard:
            return &kRepairWard;
        case RoomKind::Ward:
            return &kWard;
        case RoomKind::Arcade:
            return &kArcade;
        case RoomKind::Shop:
            return &kShop;
        case RoomKind::Clinic:
            return &kClinic;
        case RoomKind::BlackMarket:
            return &kBlackMarket;
        case RoomKind::Cinema:
            return &kCinema;
        case RoomKind::Theater:
            return &kTheater;
        case RoomKind::Square:
            return &kSquare;
        case RoomKind::Customs:
            return &kCustoms;
        case RoomKind::Apartment:
        case RoomKind::Workspace:
        case RoomKind::VacantStore:
        case RoomKind::CivicOffice:
        case RoomKind::StationHall:
            return nullptr;
    }
    return nullptr;
}

const StaffRules* FindStaffRules(RoomKind kind) noexcept {
    const VenueRules* venue = FindVenueRules(kind);
    if (IsVenue(kind)) {
        return &venue->staff;
    }
    switch (kind) {
        case RoomKind::PoliceStation:
            return &kPoliceStaff;
        case RoomKind::CrewRoom:
            return &kCrewStaff;
        case RoomKind::SiteOffice:
            return &kSiteStaff;
        case RoomKind::CourierDepot:
            return &kCourierStaff;
        default:
            return nullptr;
    }
}

bool CanVisit(RoomKind kind) noexcept { return FindVenueRules(kind) != nullptr; }

bool IsVenue(RoomKind kind) noexcept { return CanVisit(kind) && kind != RoomKind::Square && kind != RoomKind::Customs; }

bool IsHallKind(RoomKind kind) noexcept { return kind == RoomKind::Cinema || kind == RoomKind::Theater || IsWard(kind); }

bool IsWard(RoomKind kind) noexcept { return kind == RoomKind::RepairWard || kind == RoomKind::Ward; }

std::optional<RoomKind> HallKindOf(BuildingStyle style) noexcept {
    switch (style) {
        case BuildingStyle::Cinema: return RoomKind::Cinema;
        case BuildingStyle::Theater: return RoomKind::Theater;
        default: return std::nullopt;
    }
}

std::int64_t PriceOfVisit(const VenueRules& rules, std::uint32_t pricePercent) noexcept {
    return rules.price == 0
               ? 0
               : std::max<std::int64_t>(1, static_cast<std::int64_t>(rules.price) * pricePercent / 100);
}

bool IsOpen(const VenueRules& rules, std::uint32_t minuteOfDay) noexcept {
    if (rules.opensAt == rules.closesAt) {
        return true;
    }
    if (rules.opensAt < rules.closesAt) {
        return minuteOfDay >= rules.opensAt && minuteOfDay < rules.closesAt;
    }
    return minuteOfDay >= rules.opensAt || minuteOfDay < rules.closesAt;
}

std::uint32_t MinutesUntilClose(const VenueRules& rules,
                                std::uint32_t minuteOfDay) noexcept {
    if (rules.opensAt == rules.closesAt) {
        return std::numeric_limits<std::uint32_t>::max();
    }
    const auto day = static_cast<std::uint32_t>(kMinutesPerDay);
    return (rules.closesAt + day - minuteOfDay) % day;
}

std::span<const RoomKind> VenueKinds() noexcept { return kVenueKinds; }
std::span<const RoomKind> PlacesToVisit() noexcept { return kPlacesToVisit; }

std::span<const std::string_view> VenueNames(RoomKind kind) noexcept {
    switch (kind) {
        case RoomKind::Bar:
            return kBarNames;
        case RoomKind::Diner:
            return kDinerNames;
        case RoomKind::ChargingBay:
            return kChargingNames;
        case RoomKind::RepairWard:
            return kRepairNames;
        case RoomKind::Ward:
            return kWardNames;
        case RoomKind::Arcade:
            return kArcadeNames;
        case RoomKind::Shop:
            return kShopNames;
        case RoomKind::Clinic:
            return kClinicNames;
        case RoomKind::BlackMarket:
            return kBlackMarketNames;
        case RoomKind::Cinema:
            return kCinemaNames;
        case RoomKind::Theater:
            return kTheaterNames;
        case RoomKind::Apartment:
        case RoomKind::Workspace:
        case RoomKind::VacantStore:
        case RoomKind::CivicOffice:
        case RoomKind::StationHall:
        case RoomKind::Square:
        case RoomKind::Customs:
            return {};
    }
    return {};
}


std::uint32_t StaffPerShift(const Room& venue) noexcept {
    const StaffRules* rules = FindStaffRules(venue.kind);
    if (rules == nullptr) {
        return 0;
    }
    return std::max<std::uint32_t>(1, venue.capacity / rules->guestsPerWorker);
}

std::uint32_t JobsAt(const Room& room) noexcept {
    if (room.kind == RoomKind::Workspace || IsClerksRoom(room.kind)) {
        return room.capacity;
    }
    if (const StaffRules* staff = FindStaffRules(room.kind)) {
        return StaffPerShift(room) * staff->shifts;
    }
    return 0;
}

std::uint32_t ShiftSlot(EntityId robot, const StaffRules& rules) noexcept {
    return static_cast<std::uint32_t>((robot.value * 2654435761ULL >> 8U) % rules.shifts);
}

}  // namespace mechapunk::sim
