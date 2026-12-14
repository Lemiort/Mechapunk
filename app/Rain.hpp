#pragma once

#include <cstdint>
#include <memory>

#include <glm/ext/vector_float3.hpp>

#include "ParticleSystem.hpp"
#include "RenderQueue.hpp"
#include "Shader.hpp"

namespace mechapunk {

// Rain over everything the camera sees, as streaks of GPU particles. The
// drops stay where they are born and fall straight in the world, but are
// born in a box that follows the view, from the ground to over the camera:
// the weather is the city's, so wherever one looks it rains. They are drawn
// for the eye (shaders/rain.gsh): streaks one size on screen at any
// distance, falling faster as the camera pulls back, so the rain reads the
// same at every zoom and fills a new view within about a second. Must be
// created and used while the OpenGL context is current.
class RainEffect {
public:
    // `unitsPerMeter` is the world's scale.
    RainEffect(std::shared_ptr<Shader> updateShader,
               std::shared_ptr<Shader> renderShader, float unitsPerMeter);

    // Moves the rain on by `seconds` of real time. `rain` is the weather's
    // rain, 0 to sim::kMaxRain; the drops fade in and out toward it.
    // `daylight`, 0 to 1, dims the drops at night.
    // `focus` is where the camera looks, `eye` where it stands.
    void Update(float seconds, std::uint32_t rain, glm::vec3 focus,
                glm::vec3 eye, float viewDistance, float daylight);
    // Jumps to `rain` without fading, for --look-at shots.
    void Settle(std::uint32_t rain) noexcept;
    // Queues the drops, unless it is dry.
    void Submit(RenderQueue& queue) const;
    // How heavily it rains now, 0 to 1, eased like the drops.
    [[nodiscard]] float Level() const noexcept { return level_; }

private:
    ParticleSystem particles_;
    std::shared_ptr<Shader> renderShader_;
    float unitsPerMeter_;
    float level_{0.0F};
};

}  // namespace mechapunk
