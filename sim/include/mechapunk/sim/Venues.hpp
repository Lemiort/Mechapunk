#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "mechapunk/sim/City.hpp"

namespace mechapunk::sim {

// A robot's needs, each from 0 (desperate) to 1000 (fully satisfied).
struct Needs {
    static constexpr std::int32_t kMax = 1000;

    std::int32_t charge{800};     // Battery.
    std::int32_t condition{800};  // Wear and tear; repaired at hospitals.
    std::int32_t social{800};     // Company of other robots.
    std::int32_t fun{800};        // Entertainment.
};

// Change of each need over ten minutes of an activity.
struct NeedEffects {
    std::int32_t charge{};
    std::int32_t condition{};
    std::int32_t social{};
    std::int32_t fun{};
};

// The staff of a kind of venue: up to three shifts a day, starting at these
// minutes, each kStaffShiftMinutes long (or until closing), and one worker
// a shift for every guestsPerWorker places, at least one.
struct StaffRules {
    std::array<std::uint32_t, 3> shiftStarts{};
    std::uint32_t shifts{1};
    std::uint32_t lengthMinutes{480};
    std::uint32_t wage{};  // Base wage a shift.
    std::uint32_t guestsPerWorker{10};
};

// How a kind of venue works. These are game rules, not saved state: changing
// them changes behavior but never the save format.
struct VenueRules {
    std::string_view label;  // "bar", "noodle diner", ...
    // Opening hours as minutes of the day; a venue open past midnight closes
    // on a smaller minute than it opens. Equal values mean always open.
    std::uint32_t opensAt{};
    std::uint32_t closesAt{};
    std::uint32_t price{};  // Credits per visit, paid on arrival.
    // Added to the visiting robot's needs every ten minutes.
    NeedEffects effects;
    // Extra social per other guest every ten minutes, up to the cap.
    std::int32_t socialPerGuest{};
    std::int32_t socialGuestCap{};
    std::uint32_t minVisitMinutes{};
    std::uint32_t maxVisitMinutes{};
    std::uint32_t minCapacity{};
    std::uint32_t maxCapacity{};
    StaffRules staff;
};

// Rules for a room robots visit: a venue, or the central square or customs, which
// are free, have no staff rules and are no business. Nothing for apartments and workspaces.
[[nodiscard]] const VenueRules* FindVenueRules(RoomKind kind) noexcept;
// Whether City Hall's clerks work there: its offices and customs.
// REQ-323
[[nodiscard]] constexpr bool IsClerksRoom(RoomKind kind) noexcept {
    return kind == RoomKind::CivicOffice || kind == RoomKind::Customs;
}
// Whether it is a business: prices, firms, closing and founding ask this.
[[nodiscard]] bool IsVenue(RoomKind kind) noexcept;
// A hospital's rooms for patients.
// REQ-369
[[nodiscard]] bool IsWard(RoomKind kind) noexcept;
// Whether it is a hall of a venue building, a cinema's or a theater's, or a
// ward, which stand nowhere else; and the hall kind of a building's style, if it has one.
// REQ-254
[[nodiscard]] bool IsHallKind(RoomKind kind) noexcept;
[[nodiscard]] std::optional<RoomKind> HallKindOf(BuildingStyle style) noexcept;
// Whether robots go there in their time off: the venues, the square, customs.
// REQ-311
[[nodiscard]] bool CanVisit(RoomKind kind) noexcept;
// Credits a visit costs at `pricePercent` of the usual price: never less than
// one, but nothing where a visit is free.
[[nodiscard]] std::int64_t PriceOfVisit(const VenueRules& rules, std::uint32_t pricePercent) noexcept;
[[nodiscard]] bool IsOpen(const VenueRules& rules,
                          std::uint32_t minuteOfDay) noexcept;
// Minutes from `minuteOfDay` until closing; a large number when always open.
[[nodiscard]] std::uint32_t MinutesUntilClose(const VenueRules& rules,
                                              std::uint32_t minuteOfDay) noexcept;

// Staff rules for venues, police stations and crew rooms.
[[nodiscard]] const StaffRules* FindStaffRules(RoomKind kind) noexcept;
// Workers a venue needs on each of its shifts.
[[nodiscard]] std::uint32_t StaffPerShift(const Room& venue) noexcept;
// Jobs in a room: a workspace's capacity, a venue's staff on all shifts, the
// desks of a city office (how many are open: ClerkOffices).
[[nodiscard]] std::uint32_t JobsAt(const Room& room) noexcept;
// Which of its venue's shifts a robot works: fixed by the robot, so a
// venue hires for the shift a newcomer can take.
[[nodiscard]] std::uint32_t ShiftSlot(EntityId robot, const StaffRules& rules) noexcept;

// The venue kinds, the square and customs, for a robot that looks for somewhere to go.
// REQ-311
[[nodiscard]] std::span<const RoomKind> PlacesToVisit() noexcept;
// Every venue kind, for generation.
[[nodiscard]] std::span<const RoomKind> VenueKinds() noexcept;
// Name ideas for venues of a kind, for generation.
[[nodiscard]] std::span<const std::string_view> VenueNames(
    RoomKind kind) noexcept;

}  // namespace mechapunk::sim
