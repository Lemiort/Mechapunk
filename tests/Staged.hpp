#pragma once

// REQ-177
// Staged worlds for tests (task Z, step Z4): a minimal scene built by hand -
// the few buildings, rooms and robots a rule needs - instead of a generated
// city. Nothing in a stage depends on a seed but the runtime stream, and a
// staged test sets the rule's chance to 100 per cent where it has one, so it
// passes or fails the same on every seed; `ForEachSeed` runs it on several to
// prove that.
//
// The buildings stand side by side on one straight street running east (a
// node every 200 m, the lots on both sides), each on its own lot at its
// style's least size, so the walks between them are short and fixed.

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "mechapunk/sim/World.hpp"

namespace staged {

namespace sim = mechapunk::sim;

// A robot of the stage. Where it stands and what it does are the test's: by
// default it rests at home and plans its first commute; `holdUntil` keeps
// it where it is until that tick (the stage's start plus a day holds it
// through any test).
struct RobotSpec {
    std::string name;
    sim::EntityId home;               // An apartment room of the stage.
    sim::EntityId job;                // A workspace, venue or police room; none: jobless.
    sim::EntityId at;                 // The room it stands in; none: home.
    sim::RobotActivity activity{sim::RobotActivity::Resting};
    sim::EntityId patrol;             // An officer's venue on its rounds.
    sim::EntityId gang;
    sim::Tick holdUntil{};            // 0: it acts on its own from the start.
    std::int64_t credits{500};
    sim::Needs needs{};
    std::uint8_t interests{};
    std::uint8_t daysOff{};
};

class Stage {
public:
    // A stage starting at `tick` with `settings`; `seed` seeds the runtime
    // stream only.
    explicit Stage(std::uint64_t seed = 1, sim::Tick tick = 0,
                   sim::SimSettings settings = {});

    // A habitat of one apartment for `beds` robots; returns the room. Its
    // rent: `rent`, or by default the settings' dorm rent for a dorm and the
    // top base rent for a market home.
    sim::EntityId Home(std::uint32_t beds = 4,
                       sim::ApartmentClass kind = sim::ApartmentClass::Studio,
                       std::uint32_t rent = 0);
    // A workplace whose one room is a venue of `kind` for `guests`.
    sim::EntityId Venue(sim::RoomKind kind, std::uint32_t guests = 20);
    // A workplace whose one room is a workspace for `workers`.
    sim::EntityId Workspace(std::uint32_t workers = 10);
    // A workplace whose one room is a police station.
    sim::EntityId PoliceStation(std::uint32_t officers = 4);
    // Another room in the building that holds `neighbour`, on `room.floor`
    // (the building grows to fit); returns its id.
    sim::EntityId AddRoom(sim::EntityId neighbour, sim::Room room);
    // A gang with its turf on the habitat holding `turfHome` (none: no turf).
    sim::EntityId Gang(std::string name, sim::EntityId turfHome = {});
    // How two gangs stand to each other, both ways round.
    void Relate(sim::EntityId a, sim::EntityId b, sim::Stance stance);
    // A robot; returns its id.
    sim::EntityId Robot(RobotSpec spec);
    // A robot already on the stage, to set what `RobotSpec` leaves out
    // (shift start, arrests, age, memories, bonds).
    sim::Robot& RobotOf(sim::EntityId robot);
    // Leaves `edges` street edges empty before the next building, so it
    // stands `edges` * 200 m further along than it would have.
    void Skip(std::uint32_t edges);

    // The state as built so far, for a test to adjust before `Build`.
    [[nodiscard]] sim::WorldState& State() { return state_; }
    [[nodiscard]] sim::Tick Start() const { return state_.tick; }
    // The world: the economy founded, the commutes planned. A stage that does
    // not validate fails the test that built it.
    [[nodiscard]] sim::World Build();

private:
    sim::EntityId AddBuilding(sim::BuildingKind kind, sim::Room room);
    sim::Building* BuildingOf(sim::EntityId room);

    sim::WorldState state_;
    std::uint32_t lots_{};
};

// Every event a world emits from its creation on, in order.
class Recorder {
public:
    explicit Recorder(sim::World& world);
    [[nodiscard]] const std::vector<sim::SimEvent>& Events() const { return *events_; }
    [[nodiscard]] std::size_t Count(sim::EventKind kind) const;

private:
    std::shared_ptr<std::vector<sim::SimEvent>> events_;
};

// Runs `test` once per seed of 1 to `seeds`: a staged test's outcome must
// not depend on the seed, and this is how it shows it does not.
void ForEachSeed(std::uint64_t seeds, const std::function<void(std::uint64_t)>& test);

}  // namespace staged
