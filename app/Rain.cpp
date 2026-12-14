#include "Rain.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cstddef>
#include <utility>

#include <glm/geometric.hpp>

#include "mechapunk/sim/Weather.hpp"

namespace mechapunk {

namespace {
constexpr std::size_t kDrops = 40000;
// Fraction of full rain the drops fade by per second.
constexpr float kFadePerSecond = 0.4F;
// Real rain falls at about 9 m/s; drops never fall slower.
constexpr float kFallMetersPerSecond = 9.0F;
// Seen from `d` away the drops fall d * kFallPerDistance per second, so the
// rain moves the same on screen at every zoom.
constexpr float kFallPerDistance = 1.1F;
// The drops fill a box over everything the camera sees: from the ground to
// d * kAboveEye over the camera, d * kReach to each side of a point
// d * kAhead in front of it: the view to well past what it looks at. Any
// farther, streaks of one size on screen would crowd into a curtain.
constexpr float kReach = 1.4F;
constexpr float kAhead = 1.0F;
constexpr float kAboveEye = 0.1F;
// A drop's streak, as a share of its distance from the camera (the rain
// shader draws streaks one size on screen): about a pixel wide, 3 % long.
constexpr float kWidthPerDistance = 0.0011F;
constexpr float kStreakPerDistance = 0.03F;
// Streaks show at half strength d * kFadeDistance from the camera.
constexpr float kFadeDistance = 1.0F;
constexpr glm::vec3 kDropColor{0.62F, 0.68F, 0.8F};
}  // namespace

RainEffect::RainEffect(std::shared_ptr<Shader> updateShader,
                       std::shared_ptr<Shader> renderShader, float unitsPerMeter)
    : particles_(gsl_lite::not_null{std::move(updateShader)},
                 gsl_lite::not_null{renderShader}, kDrops),
      renderShader_(std::move(renderShader)),
      unitsPerMeter_(unitsPerMeter) {}

void RainEffect::Update(float seconds, std::uint32_t rain, glm::vec3 focus,
                        glm::vec3 eye, float viewDistance, float daylight) {
    const float target =
        static_cast<float>(rain) / static_cast<float>(sim::kMaxRain);
    const float step = kFadePerSecond * seconds;
    const bool wasDry = level_ <= 0.0F;
    level_ = level_ < target ? std::min(target, level_ + step)
                             : std::max(target, level_ - step);
    if (level_ <= 0.0F) {
        return;
    }
    if (wasDry) {
        // Fill the view at once instead of waiting for drops to be born.
        particles_.Reset();
    }
    const float speed = std::max(kFallMetersPerSecond * unitsPerMeter_,
                                 viewDistance * kFallPerDistance);
    glm::vec3 ahead{focus.x - eye.x, 0.0F, focus.z - eye.z};
    const float aheadLength = glm::length(ahead);
    ahead = aheadLength > 1e-5F ? ahead / aheadLength : glm::vec3{0.0F};
    const glm::vec3 middle = eye + (ahead * (viewDistance * kAhead));
    const float reach = viewDistance * kReach;
    const float height = std::max(eye.y, 0.0F) + (viewDistance * kAboveEye);
    particles_.SetEmitter(
        {.boxMin = {middle.x - reach, 0.0F, middle.z - reach},
         .boxMax = {middle.x + reach, height, middle.z + reach},
         // A little wind from the west.
         .velocity = {speed * 0.08F, -speed, 0.0F},
         .velocityJitter = {speed * 0.02F, speed * 0.1F, speed * 0.02F},
         .lifetime = height / speed});
    // Drizzle shows faintly, a downpour as a curtain.
    particles_.SetLook({.color = kDropColor * (0.3F + (0.7F * daylight)),
                        .opacity = level_ * (0.25F + (0.35F * level_)),
                        .width = kWidthPerDistance,
                        .stretch = kStreakPerDistance / speed});
    // The streaks fade with their distance against the zoom (rain.gsh); the
    // program keeps the value for the particle system's draw.
    renderShader_->Use();
    glUniform1f(renderShader_->GetUniformLocation("fadeDistance"), viewDistance * kFadeDistance);
    particles_.Update(std::min(seconds, 0.1F));
}

void RainEffect::Settle(std::uint32_t rain) noexcept {
    level_ = static_cast<float>(rain) / static_cast<float>(sim::kMaxRain);
    particles_.Reset();
}

void RainEffect::Submit(RenderQueue& queue) const {
    if (level_ > 0.0F) {
        queue.SubmitParticles(particles_);
    }
}

}  // namespace mechapunk
