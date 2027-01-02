#pragma once

// The points of a robot's walk, kept while its step lasts: building them from
// the route for every picture took most of a rush hour's processor time.
// REQ-363

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "WalkPoint.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk {

// A room a walk begins or ends in, and the spot its robot takes there.
struct KeptSpot {
    sim::EntityId room;
    std::size_t spot{};
    std::size_t count{};
    std::size_t staffSpots{};
    bool home{false};
    bool known{false};  // The room has ways.
};

// The three points a rider's step in and ride are drawn from.
struct KeptLift {
    WalkPoint door;
    WalkPoint insideFrom;
    WalkPoint insideTo;
};

struct KeptWay {
    // What it was built from.
    std::vector<sim::RouteStep> route;
    std::size_t step{};
    sim::Tick departs{};
    sim::Tick arrives{};
    KeptSpot out;
    KeptSpot in;
    // The buildings its points were read off: it goes when one is planned anew.
    std::vector<sim::EntityId> buildings;
    // What it holds.
    std::vector<WalkPoint> walk;
    std::optional<KeptLift> lift;  // For an elevator step.
};

// The kept walks, one a robot.
class StepWays {
public:
    // The walk kept for `robot`, if it was built for this route at this step
    // between these minutes; the spots are for the caller to check.
    [[nodiscard]] const KeptWay* Find(sim::EntityId robot, const std::vector<sim::RouteStep>& route, std::size_t step,
                                    sim::Tick departs, sim::Tick arrives) const;
    void Keep(sim::EntityId robot, KeptWay way);
    // Drops every walk read off `building`'s plan.
    void Drop(sim::EntityId building);
    void Clear() { ways_.clear(); }
    [[nodiscard]] std::size_t Size() const { return ways_.size(); }

private:
    std::unordered_map<std::uint64_t, KeptWay> ways_;  // By robot.
};

}  // namespace mechapunk
