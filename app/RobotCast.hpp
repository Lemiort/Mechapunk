#pragma once

// The robots of one picture drawn from their parts (tasks T037, T038, T042;
// REQ-282): the city view says who is where and doing what, and the cast
// gives the crowds their looks, clips and times. The selected robot
// gets an outline.

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Camera.hpp"
#include "RenderQueue.hpp"
#include "RobotCrowds.hpp"
#include "RobotMotion.hpp"
#include "RobotTalks.hpp"
#include "ShadowReach.hpp"
#include "SimulationHost.hpp"

namespace mechapunk {

class RobotStore;

// What a robot has on besides its own: the courier's uniform, and the bag it
// carries its shopping in.
// REQ-328 REQ-347
struct RobotOutfit {
    bool uniform{};
    bool bag{};
    float raised{};  // Of the place it sits at over the floor: a stool's.
    RobotTask task{RobotTask::None};  // What it is at now. REQ-366
    double leavesAt{};                // The minute it goes on, if it has a task.
};
[[nodiscard]] RobotOutfit OutfitOf(const RobotFrame& robot);

// A shopping bag in this picture, by the middle of its bottom.
struct CarriedBag {
    glm::vec3 position{0.0F};
    float yawDegrees{};
    float scale{1.0F};
};

class RobotCast {
public:
    // `store` may be null or without crowds; then `Add` draws nobody.
    explicit RobotCast(const RobotStore* store) : store_(store) {}

    // Before the city's robots are added.
    // `talks` are those of minute `tick`. REQ-365
    void Begin(float frameSeconds, bool paused,
               std::shared_ptr<const RobotDirectory> directory,
               std::shared_ptr<const RobotTalkMap> talks = nullptr, double tick = 0.0);
    // A robot at `position`, facing `yawDegrees` about +Y, `scale` world
    // units a metre. A walker's legs follow how far it has moved since the
    // last picture. One that has no look or clip is not drawn. In uniform
    // it is dressed as a courier, else in its own clothes. On stairs it is
    // `steps` up them.
    // REQ-284, REQ-328, REQ-352
    void Add(std::uint64_t id, RobotAct act, glm::vec3 position,
             float yawDegrees, float scale, bool selected, RobotOutfit outfit = {}, float steps = 0.0F);
    // The bags of those added since `Begin`.
    [[nodiscard]] const std::vector<CarriedBag>& Bags() const noexcept { return bags_; }
    // Queues those added since `Begin` that a picture from `camera` needs.
    void Submit(RenderQueue& queue, const Camera& camera, const ShadowReach& reach);
    // Those added since `Begin`, as they stand.
    [[nodiscard]] const std::vector<RobotToDraw>& Drawn() const noexcept { return drawn_; }
    // The selected robot of the last `Submit`, for GameRenderer::Outline.
    [[nodiscard]] std::vector<InstanceGroupCommand> Outlined() const;

private:
    // Where a robot was last drawn and how many rounds its legs have made.
    struct Gait {
        glm::vec3 place{};
        double rounds{};
        std::uint64_t picture{};
    };

    const RobotStore* store_;
    std::unordered_map<std::uint64_t, Gait> gaits_;
    std::uint64_t picture_{};
    bool paused_{};
    std::shared_ptr<const RobotDirectory> directory_;
    std::unordered_map<std::uint64_t, std::vector<RobotPiece>> looks_;
    std::unordered_map<std::uint64_t, std::vector<RobotPiece>> uniforms_;
    std::vector<RobotToDraw> drawn_;
    std::vector<CarriedBag> bags_;
    std::vector<RobotToDraw> selected_;
    // By part.
    std::vector<float> heights_;
    double seconds_{};
    RobotTalks talks_;
    float frameSeconds_{};
};

}  // namespace mechapunk
