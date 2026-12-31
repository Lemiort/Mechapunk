#include "Openings.hpp"

#include <array>
#include <cstdint>
#include <vector>

#include "CivicOffices.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {

OpenJobs FindOpenJobs(const WorldState& state, const RoomIndex& rooms, EntityId robot,
                      const StaffOfJobs& staff) {
    OpenJobs open;
    // A building a project is still raising takes no staff: none of its rooms
    // is an opening until the project is done (task D, step D2c). Its site
    // office is the one exception, and the last loop below asks no skip: that
    // room exists only while the project is going up (step D3d turns it into
    // a vacant unit when the project ends), so it is where the builders work.
    const auto onSite = [&state](const RoomRef& place) {
        return IsUnderConstruction(state.projects, place.building->id);
    };
    const auto taken = [&](const Room& room) {
        const auto found = staff.find(JobKey(room, robot));
        return found != staff.end() ? found->second : 0U;
    };
    const auto cannotWait = [&](const Room& room) {
        return room.kind == RoomKind::CrewRoom || (OpensEveryDay(room.kind) && taken(room) < kStaffForEveryDay);
    };
    for (const RoomRef& workspace : rooms.RoomsOfKind(RoomKind::Workspace)) {
        if (!onSite(workspace) && taken(*workspace.room) < workspace.room->capacity) {
            open.jobs.push_back(workspace.room->id);
        }
    }
    for (const RoomKind kind : VenueKinds()) {
        for (const RoomRef& venue : rooms.RoomsOfKind(kind)) {
            if (!onSite(venue) && taken(*venue.room) < StaffPerShift(*venue.room)) {
                open.jobs.push_back(venue.room->id);
            }
        }
    }
    // Police stations, crew rooms and courier depots: one slot per capacity,
    // checked via JobKey.
    for (const RoomKind kind : std::array{RoomKind::PoliceStation, RoomKind::CrewRoom, RoomKind::CourierDepot}) {
        for (const RoomRef& room : rooms.RoomsOfKind(kind)) {
            if (!onSite(room) && taken(*room.room) < StaffPerShift(*room.room)) {
                open.jobs.push_back(room.room->id);
                if (cannotWait(*room.room) && !open.urgent.IsValid()) {
                    open.urgent = room.room->id;
                }
            }
        }
    }
    // REQ-305
    for (const ClerkOffice& office : ClerkOffices(state.city, state.settings.civic, state.robots.size())) {
        if (taken(*office.room) < office.places) {
            open.jobs.push_back(office.room->id);
            if (cannotWait(*office.room) && !open.urgent.IsValid()) {
                open.urgent = office.room->id;
            }
        }
    }
    // Site offices: the builders' jobs, asked for the same way but without the
    // skip above, since the office is the site's own room and stands only while
    // the project is up.
    for (const RoomRef& office : rooms.RoomsOfKind(RoomKind::SiteOffice)) {
        if (taken(*office.room) < StaffPerShift(*office.room)) {
            open.jobs.push_back(office.room->id);
        }
    }
    return open;
}

// REQ-274
const OpenJobs& Openings::For(EntityId robot) {
    List& list = lists_.at(ShiftSlot(robot, StaffRules{.shifts = kSlots}));
    if (!list.known) {
        list = {.known = true, .open = FindOpenJobs(*state_, *rooms_, robot, staff_)};
        ++made_;
    }
    return list.open;
}

void Openings::Hire(EntityId robot, EntityId job) {
    const Room& room = *rooms_->Find(job)->room;
    const std::uint32_t holders = ++staff_[JobKey(room, robot)];
    std::uint32_t places = room.kind == RoomKind::Workspace ? room.capacity : StaffPerShift(room);
    if (IsClerksRoom(room.kind)) {
        for (const ClerkOffice& office : ClerkOffices(state_->city, state_->settings.civic, state_->robots.size())) {
            places = office.room->id == job ? office.places : places;
        }
    }
    if (holders >= places || (OpensEveryDay(room.kind) && holders == kStaffForEveryDay)) {
        for (List& list : lists_) {
            list.known = false;
        }
    }
}

}  // namespace mechapunk::sim
