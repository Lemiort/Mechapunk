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
#include "ShadowReach.hpp"
#include "SimulationHost.hpp"

namespace mechapunk {

class RobotStore;

class RobotCast {
public:
    // `store` may be null or without crowds; then `Add` draws nobody.
    explicit RobotCast(const RobotStore* store) : store_(store) {}

    // Before the city's robots are added.
    void Begin(float frameSeconds, bool paused,
               std::shared_ptr<const RobotDirectory> directory);
    // A robot at `position`, facing `yawDegrees` about +Y, `scale` world
    // units a metre. A walker's legs follow how far it has moved since the
    // last picture. One that has no look or clip is not drawn. In `uniform`
    // it is dressed as a courier, else in its own clothes.
    // REQ-284, REQ-328
    void Add(std::uint64_t id, RobotAct act, glm::vec3 position,
             float yawDegrees, float scale, bool selected, bool uniform = false);
    // Queues those added since `Begin` that a picture from `camera` needs.
    void Submit(RenderQueue& queue, const Camera& camera, const ShadowReach& reach);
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
    std::vector<RobotToDraw> selected_;
    // By part.
    std::vector<float> heights_;
    double seconds_{};
    float frameSeconds_{};
};

}  // namespace mechapunk
