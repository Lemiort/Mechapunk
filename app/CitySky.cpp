// The sky over the city and the sun's place through the day: NEE's
// atmosphere model lit by the sun and a moon opposite it, with the city's
// own touches (its light on the horizon and the clouds, stars, rain). The
// sun and sky lights follow it.

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "CityView.hpp"
#include "CityViewInternal.hpp"

namespace mechapunk {
namespace {
using glm::vec3;

// Sunlight at the top of the air, a tint and lux; the air dims and reddens
// it. The game's light is a scale of its own (UpdateLights brings the sun's
// down to about 1.1 at noon), not real daylight.
constexpr vec3 kSunTint{1.0F, 0.97F, 0.93F};
constexpr float kSunlight = 20.0F;
// A full moon, far brighter than a real one so the night sky reads.
constexpr vec3 kMoonTint{1.0F, 1.0F, 1.1F};
constexpr float kMoonlight = 1.0F;
constexpr float kSunRadiusDegrees = 1.2F;
constexpr float kMoonRadiusDegrees = 1.4F;
constexpr float kStars = 1.5F;
// The city's light on the haze over the horizon, at night.
constexpr vec3 kCityGlow{0.1F, 0.03F, 0.12F};
// Rain clouds by day, and lit from below by the city at night.
constexpr vec3 kCloud{0.32F, 0.34F, 0.38F};
constexpr vec3 kCloudAtNight{0.05F, 0.025F, 0.06F};
// The land around the city, as much light as it reflects.
constexpr vec3 kGround{0.12F, 0.12F, 0.13F};
}  // namespace

vec3 CityView::TowardSun(double minuteOfDay) {
    // The sun travels from east (+x) to west (-x) across the south.
    const float height = SunHeight(minuteOfDay);
    const double phase = std::asin(std::clamp(height, -1.0F, 1.0F));
    const bool morning = minuteOfDay < 13.0 * 60.0;
    const auto horizontal = static_cast<float>(std::cos(phase) * (morning ? 1.0 : -1.0));
    return glm::normalize(vec3{horizontal, height, 0.35F});
}

vec3 CityView::SunWay(double minuteOfDay) {
    vec3 toward = TowardSun(minuteOfDay);
    toward.y = std::max(toward.y, 0.05F);
    return -glm::normalize(toward);
}

SkySettings CityView::SkyAt(double minuteOfDay, float overcast) {
    const float daylight = DaylightAt(minuteOfDay);
    const vec3 sun = TowardSun(minuteOfDay);
    SkySettings sky{.enabled = true, .model = SkyModel::Atmosphere};
    sky.ground = kGround;
    sky.sun = {.direction = sun,
               .color = kSunTint,
               .illuminance = Illuminance{kSunlight},
               .radiusDegrees = kSunRadiusDegrees};
    sky.moon = {.direction = -sun,
                .color = kMoonTint,
                .illuminance = Illuminance{kMoonlight},
                .radiusDegrees = kMoonRadiusDegrees};
    sky.stars = kStars;
    sky.horizonGlow = kCityGlow * (1.0F - daylight);
    sky.cloudColor = glm::mix(kCloudAtNight, kCloud, daylight);
    sky.cloudCover = 0.85F * std::clamp(overcast, 0.0F, 1.0F);
    return sky;
}

vec3 CityView::SkyLightOf(const SkySettings& sky) {
    // The sky's mean color over the city: straight up and all round low.
    vec3 sum = SkyRadiance(sky, {0.0F, 1.0F, 0.0F});
    const std::array<vec3, 4> low{vec3{1.0F, 0.3F, 0.0F}, vec3{-1.0F, 0.3F, 0.0F},
                                  vec3{0.0F, 0.3F, 1.0F}, vec3{0.0F, 0.3F, -1.0F}};
    for (const vec3& direction : low) {
        sum += SkyRadiance(sky, direction) * 0.25F;
    }
    return sum * 0.5F;
}

}  // namespace mechapunk
