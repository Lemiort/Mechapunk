#pragma once

// What the player has selected, and how a click or a link changes it. Plain
// data, so the tests read the rules without a window.

#include <algorithm>
#include <cstdint>

#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// What the player has opened and selected. Ids are none when unset.
struct Selection {
    // Building shown as a cutaway, and the floor being looked at.
    sim::EntityId building;
    std::uint32_t floor{};
    sim::EntityId room;
    sim::EntityId robot;
    // The organization shown in the inspector; the camera and the cutaway
    // ignore it.
    sim::EntityId organization;
    // A gang selected from the Statistics window or a member's page.
    sim::EntityId gang;
    // The building site being looked at: the id of the building whose project
    // is raising it (see sim::Project), set by a project link; the camera and
    // the cutaway ignore it, as they ignore the gang.
    sim::EntityId project;
    // A metro line or a station shown in the inspector, by index (task N,
    // step N9); UINT32_MAX when none.
    std::uint32_t line{UINT32_MAX};
    std::uint32_t station{UINT32_MAX};
};

// What a click hit: a robot, a room of the open building, or a building.
struct Pick {
    sim::EntityId building;
    sim::EntityId room;
    sim::EntityId robot;
};

// The selection after a click on a robot, a room or the open building itself.
// Each closes the organization's page.
// REQ-006
[[nodiscard]] inline Selection AfterClick(Selection now, const Pick& pick) {
    now.robot = pick.robot;
    now.room = pick.robot.IsValid() ? sim::EntityId{} : pick.room;
    now.organization = {};
    return now;
}

// The selection after a link or a page asked for `next`; `floors` is how many
// the building it names has.
// REQ-006
[[nodiscard]] inline Selection AfterRequest(Selection now, const Selection& next,
                                            std::uint32_t floors) {
    if (next.organization.IsValid() && !next.robot.IsValid() && !next.room.IsValid() &&
        !next.building.IsValid()) {
        now.organization = next.organization;
        now.robot = {};
        now.room = {};
        // A page selected in place names no gang and no project, so neither
        // page is what the player is looking at any more.
        now.gang = {};
        now.project = {};
        return now;
    }
    if (!next.building.IsValid()) {
        now = next;
        now.organization = {};
        return now;
    }
    if (next.building != now.building) {
        now = {.building = next.building};
    }
    now.floor = std::min(next.floor, floors > 0 ? floors - 1 : 0);
    now.room = next.room;
    now.robot = next.robot;
    now.organization = {};
    // A gang link names its turf to move the camera and the gang to choose the
    // page, and both must survive. A project link names its building and the
    // project the same way.
    now.gang = next.gang;
    now.project = next.project;
    return now;
}

}  // namespace mechapunk
