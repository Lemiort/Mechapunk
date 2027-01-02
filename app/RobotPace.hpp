#pragma once

// Placing every walking robot for every picture took most of a rush hour. Those
// near and in sight are still placed each time; the others every few pictures,
// in turns by id, and those walking or waiting are carried on in between.
// REQ-363

#include <cstdint>
#include <functional>
#include <unordered_map>

#include <glm/ext/vector_float3.hpp>

#include "Placement.hpp"
#include "TrainPose.hpp"

namespace mechapunk {

class RobotPace {
public:
    // The longest a robot is carried on before it is placed again, in minutes
    // and in pictures.
    static constexpr double kCarried = 0.06;
    static constexpr std::uint64_t kPictures = 4;

    struct Seen {
        double tick{};
        RobotPlacement placed{};
        glm::vec3 velocity{0.0F};  // World units a minute.
        bool gone{false};          // On no picture: nowhere, or inside a building.
        double since{};            // The start of the step it was on.
    };

    // A new picture of minute `tick`, showing `floor` of `open`.
    void NewPicture(double tick, sim::EntityId open, std::uint32_t floor);
    // Forgets everybody: the city or a plan changed.
    void Clear() { seen_.clear(); }
    // What is known of `robot` and still holds at this picture's minute.
    [[nodiscard]] const Seen* Recall(sim::EntityId robot) const;
    // Whether `robot`'s turn to be placed has come.
    [[nodiscard]] bool Due(sim::EntityId robot) const { return (robot.value + picture_) % period_ == 0; }
    // It was placed now; `placed` is null when it is on no picture. One that is
    // not `steady` on its way - in a train or a lift, or on stairs - is not
    // carried on, and is placed again at the next.
    void Note(sim::EntityId robot, const RobotPlacement* placed, bool steady = true, double since = 0.0);
    // Where it is by now.
    [[nodiscard]] RobotPlacement Carried(const Seen& seen) const;
    // The train of `run` of `line` at minute `tick`, as `pose` works it out: once
    // for all who ride it.
    [[nodiscard]] const TrainPose& Train(std::uint32_t line, std::uint32_t run, double tick, const std::function<TrainPose()>& pose);

private:
    std::unordered_map<std::uint64_t, Seen> seen_;
    std::unordered_map<std::uint64_t, TrainPose> trains_;  // At `trainsAt_`.
    double trainsAt_{};
    double tick_{};
    sim::EntityId open_;
    std::uint32_t floor_{};
    std::uint64_t picture_{};
    std::uint64_t period_{1};
};

}  // namespace mechapunk
