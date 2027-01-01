#pragma once

// What the player has selected, and how a click or a link changes it. Plain
// data, so the tests read the rules without a window.

#include <algorithm>
#include <cstdint>
#include <optional>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Trade.hpp"

namespace mechapunk {

// The line of an intercity train's cars, a number no metro line has.
// REQ-344
inline constexpr std::uint32_t kIntercityLine = UINT32_MAX - 1;

// One car of a train. Of a metro train car 0 leads when the train leaves its depot, and
// the numbers stay with the cars when the train turns round (TrainPick.hpp).
// Of the intercity, `train` is the day's and car 0 the one nearest the buffers.
// REQ-342, REQ-344
struct TrainCar {
    std::uint32_t line{};
    std::uint32_t train{};
    std::uint32_t car{};
    bool operator==(const TrainCar&) const = default;
};

// A box of goods in store, or a bottle on a back bar: the `number`th of its kind
// in its place, a room or, where the rooms of a building store together, the
// building (StoredBoxes.hpp).
// REQ-357
struct BoxId {
    sim::EntityId place;
    sim::ItemKind kind{};
    std::int64_t number{};
    bool operator==(const BoxId&) const = default;
};

// Whether the goods of a workplace stand with those of its building's others: on
// the racks, or in the hall. In a building without either each has its own.
[[nodiscard]] inline bool SharesStore(const sim::Room& room) {
    return room.kind == sim::RoomKind::Workspace && !sim::IsOffice(room);
}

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
    // A car of one of `line`'s trains: its page instead of the line's, and its
    // outline. REQ-342
    std::uint32_t train{UINT32_MAX};
    std::uint32_t car{};
    // A box in the open building. REQ-357
    std::optional<BoxId> box{};
};

[[nodiscard]] inline bool IsIntercity(const TrainCar& car) { return car.line == kIntercityLine; }

[[nodiscard]] inline Selection SelectionOf(const TrainCar& car) {
    return {.line = car.line, .train = car.train, .car = car.car};
}

// The car that is selected; none when the line alone is.
// REQ-342
[[nodiscard]] inline std::optional<TrainCar> SelectedCar(const Selection& selection) {
    if (selection.line == UINT32_MAX || selection.train == UINT32_MAX) {
        return std::nullopt;
    }
    return TrainCar{.line = selection.line, .train = selection.train, .car = selection.car};
}

// Whether the camera can be locked on what is selected: a robot or a car.
// REQ-345
[[nodiscard]] inline bool CanLockOn(const Selection& selection) {
    return selection.robot.IsValid() || SelectedCar(selection).has_value();
}

// The selection with its train let go.
[[nodiscard]] inline Selection WithoutTrain(Selection selection) {
    if (SelectedCar(selection)) {
        selection.line = UINT32_MAX;
        selection.train = UINT32_MAX;
        selection.car = 0;
    }
    return selection;
}

// A floor of a building; no building outdoors.
struct FloorPlace {
    sim::EntityId building;
    std::uint32_t floor{};
};

// Keeps the floor open on which the robot or the car is that the camera is
// locked on, and no building while it is outdoors.
// REQ-340, REQ-344
class FollowedFloor {
public:
    // A building opened has its furniture, and the ways round it put a walker at
    // the door a little further in or out than the closed one's. So a building
    // just opened for a walker stays open for this many minutes.
    static constexpr double kHoldMinutes = 0.1;

    [[nodiscard]] Selection After(const Selection& now, const FloorPlace& place, double tick) {
        if (place.building == now.building && (!place.building.IsValid() || place.floor == now.floor)) {
            return now;
        }
        if (place.building != now.building) {
            const bool justOpened = now.building == opened_ && tick >= openedAt_ && tick < openedAt_ + kHoldMinutes;
            if (!place.building.IsValid() && justOpened) {
                return now;
            }
            opened_ = place.building;
            openedAt_ = tick;
        }
        return {.building = place.building,
                .floor = place.floor,
                .robot = now.robot,
                .line = now.line,
                .train = now.train,
                .car = now.car};
    }

private:
    sim::EntityId opened_;  // The building opened last, and when.
    double openedAt_{};
};

// What a click hit: a robot, a car of a train, a box of goods or a room of the
// open building, or a building.
struct Pick {
    sim::EntityId building;
    sim::EntityId room;
    sim::EntityId robot;
    std::optional<TrainCar> car;
    std::optional<BoxId> box{};
};

// The selection after a click on a robot, a car, a room or the open building
// itself. Each closes the organization's page. A car closes the open building
// too, unless the pick names it: the station round its train.
// REQ-006, REQ-344
[[nodiscard]] inline Selection AfterClick(Selection now, const Pick& pick) {
    if (pick.car) {
        Selection next = SelectionOf(*pick.car);
        if (pick.building.IsValid() && pick.building == now.building) {
            next.building = now.building;
            next.floor = now.floor;
        }
        return next;
    }
    now = WithoutTrain(now);
    now.robot = pick.robot;
    now.room = pick.robot.IsValid() ? sim::EntityId{} : pick.room;
    now.box = pick.box;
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
        now = WithoutTrain(now);
        now.organization = next.organization;
        now.robot = {};
        now.room = {};
        now.box = {};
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
    now.line = next.line;
    now.train = next.train;
    now.car = next.car;
    now.box = next.box;
    now.organization = {};
    // A gang link names its turf to move the camera and the gang to choose the
    // page, and both must survive. A project link names its building and the
    // project the same way.
    now.gang = next.gang;
    now.project = next.project;
    return now;
}

}  // namespace mechapunk
