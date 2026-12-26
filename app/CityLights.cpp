// Street and window lights, and how they follow the time of day.

#include "CityView.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "CityViewInternal.hpp"

namespace mechapunk {
namespace {

// Signs glow by themselves; their lights only spill onto nearby walls and
// pavement.
constexpr float kNeonPower = 0.03F;

// The sun light at noon is about 1.1 (the sky model's sunlight is 20).
constexpr float kSunlightScale = 0.058F;
// The sky model's sky is darker than the light it gives a street walled by
// buildings that reflect it; brought up to the old fill's brightness.
constexpr float kSkyLightScale = 1.3F;

constexpr vec3 kNightSky{0.04F, 0.04F, 0.1F};

// Faint light from above while a building is open, so dark rooms still read.
constexpr vec3 kInspectionLight{0.18F, 0.18F, 0.21F};

constexpr float kLampPower = 0.009F;

// Where unused lights wait, far under the city.
constexpr float kHiddenDepth = -1000.0F;

constexpr float kStreetLampCutoff = 62.0F;

constexpr vec3 kStreetLampColor{1.2F, 0.94F, 0.6F};

// A train's head lamps: a cool white beam down onto the rails ahead, narrow,
// since a spot light reaches on as far as its cone does.
constexpr vec3 kHeadlampColor{1.1F, 1.05F, 0.95F};

constexpr float kHeadlampCutoff = 14.0F;

// Scene lights kept for the trains nearest the camera's focus: a spot light
// for each driving end's head lamps and a point light in each car's saloon.
constexpr std::size_t kTrainBeamPool = 12;

constexpr std::size_t kTrainSaloonPool = 24;

// A car's saloon lamp: the warm light of the lamps in the city's rooms.
constexpr vec3 kSaloonLampColor{1.0F, 0.8F, 0.55F};

// Lights kept lit nearest the camera's focus; every one costs two passes of
// the deferred renderer. Glowing signs and lamp bulbs still show far away.
constexpr std::size_t kNeonLightBudget = 96;

constexpr std::size_t kStreetLampBudget = 64;

// The farthest quarter of a budget fades out, so lights don't pop as the
// camera moves.
constexpr float kBudgetFade = 0.25F;

// How bright each of `positions` should be: 1 for the `budget` nearest
// `focus` (ground distance), fading over the farthest of them, 0 beyond.
std::vector<float> NearestWeights(std::span<const vec3> positions, vec3 focus,
                                  std::size_t budget) {
    std::vector<float> weights(positions.size(), 0.0F);
    std::vector<std::pair<float, std::size_t>> byDistance;
    byDistance.reserve(positions.size());
    for (std::size_t index = 0; index < positions.size(); ++index) {
        const vec2 offset{positions[index].x - focus.x, positions[index].z - focus.z};
        byDistance.emplace_back(glm::dot(offset, offset), index);
    }
    const std::size_t kept = std::min(budget, byDistance.size());
    std::ranges::partial_sort(byDistance, byDistance.begin() + static_cast<std::ptrdiff_t>(kept));
    const auto fadeFrom = static_cast<std::size_t>(static_cast<float>(budget) * (1.0F - kBudgetFade));
    for (std::size_t rank = 0; rank < kept; ++rank) {
        weights[byDistance[rank].second] =
            rank < fadeFrom ? 1.0F
                            : 1.0F - (static_cast<float>(rank - fadeFrom + 1) /
                                      static_cast<float>(budget - fadeFrom + 1));
    }
    return weights;
}

}  // namespace

void CityView::AddLights(Scene& scene) {
    // Each light's colour is how bright a white surface facing it shows
    // (LightOn); UpdateLights sets them.
    scene.AddDirectionalLight(DirectionalLight(0.0F, -1.0F, 0.0F, 0.0F, 0.0F,
                                               0.0F, LightOn(1.0F)));  // sun
    // NEE enables shadows on every directional light it builds; only the sun
    // should cast one. A fill's shadow falls beside the sun's and points a
    // different way, so the two fills turn theirs off.
    DirectionalLight& skyFill =
        scene.AddDirectionalLight(DirectionalLight(0.4F, -1.0F, 0.6F, 0.0F, 0.0F,
                                                   0.0F, LightOn(1.0F)));  // sky fill
    skyFill.SetShadowsEnabled(false);
    DirectionalLight& inspection =
        scene.AddDirectionalLight(DirectionalLight(-0.3F, -1.0F, -0.4F, 0.0F, 0.0F,
                                                   0.0F, LightOn(1.0F)));  // inspection
    inspection.SetShadowsEnabled(false);
    // The trains' head lamps first, so the street lamps SyncLights adds as
    // the city grows follow them.
    trainBeamStart_ = scene.GetSpotLights().size();
    for (std::size_t beam = 0; beam < kTrainBeamPool; ++beam) {
        scene.AddSpotLight(SpotLight(0.0F, kHiddenDepth, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, kHiddenDepth, 0.0F,
                                     kHeadlampCutoff, WorldIntensity(0.0F)));
    }
    SyncLights(scene);
    trainSaloonStart_ = scene.GetPointLights().size();
    for (std::size_t saloon = 0; saloon < kTrainSaloonPool; ++saloon) {
        scene.AddPointLight(PointLight(0.0F, kHiddenDepth, 0.0F, 0.0F, 0.0F, 0.0F, WorldIntensity(kLampPower)));
    }
    lampPoolStart_ = scene.GetPointLights().size();
    for (std::size_t lamp = 0; lamp < kLampPool; ++lamp) {
        scene.AddPointLight(PointLight(0.0F, kHiddenDepth, 0.0F, 0.0F, 0.0F,
                                       0.0F, WorldIntensity(kLampPower)));
    }
}

void CityView::SyncLights(Scene& scene) {
    // Street lamps of streets the city grew since the last call (all of them
    // the first time): a spot light each, off by day like the others.
    for (; streetLampsLit_ < streetLamps_.size(); ++streetLampsLit_) {
        // As bright under the lamp as the lamps were before they fell off
        // with distance: the pavement is the bulb's height away.
        const vec3& bulb = streetLamps_[streetLampsLit_];
        scene.AddSpotLight(SpotLight(bulb.x, 0.0F, bulb.z, 0.0F, 0.0F, 0.0F,
                                     bulb.x, bulb.y, bulb.z, kStreetLampCutoff,
                                     WorldIntensity(bulb.y * bulb.y)));
    }
    // REQ-040
    for (NeonSign& sign : neonSigns_) {
        if (sign.lit) {
            continue;
        }
        sign.lit = true;
        const Neon fresh{.lightIndex = scene.GetPointLights().size(),
                         .color = sign.color,
                         .building = sign.building,
                         .position = sign.position,
                         .unit = sign.unit};
        const auto spare = std::ranges::find_if(neons_, [](const Neon& neon) { return neon.retired; });
        if (spare != neons_.end()) {
            const std::size_t light = spare->lightIndex;
            *spare = fresh;
            spare->lightIndex = light;
            continue;
        }
        neons_.push_back(fresh);
        scene.AddPointLight(PointLight(sign.position.x, sign.position.y, sign.position.z,
                                       sign.color.r, sign.color.g, sign.color.b,
                                       WorldIntensity(kNeonPower)));
    }
}

void CityView::UpdateLights(Scene& scene, double minuteOfDay,
                            const Selection& selection, vec3 focus,
                            float overcast) const {
    const float daylight = DaylightAt(minuteOfDay);
    // The sun's light is what comes through the air (red and dim near the
    // horizon) less what the clouds hide; the sky light is the drawn sky's
    // mean color, never darker than the night sky.
    const float sun = 1.0F - (0.75F * overcast);
    const auto directional = scene.GetDirectionalLights();
    if (directional.size() >= 3) {
        const SkySettings sky = SkyAt(minuteOfDay, overcast);
        vec3 toward = sky.sun.direction;
        toward.y = std::max(toward.y, 0.05F);
        directional[0].SetDirection(-glm::normalize(toward));
        directional[0].SetColor(LightThroughSky(sky, sky.sun) * kSunlightScale * sun);
        directional[1].SetColor(glm::max(LinearColor(kNightSky) * (1.0F - (0.35F * overcast)),
                                         SkyLightOf(sky) * kSkyLightScale));
        // Brighter at night, when the sky no longer lights the rooms.
        directional[2].SetColor(selection.building.IsValid()
                                    ? LinearColor(kInspectionLight) * (2.0F - daylight)
                                    : vec3(0.0F));
    }
    // Neon dims in daylight but never goes out. Lights shine through walls,
    // so the open building's own signs are off while it is inspected.
    const float neon = 1.0F - (0.75F * daylight);
    assets_.palette->SetGlow(neon);
    if (assets_.windows != nullptr) {
        assets_.windows->SetGlow(neon);
    }
    if (assets_.facades != nullptr) {
        assets_.facades->SetGlow(neon);
    }
    const auto points = scene.GetPointLights();
    std::vector<vec3> neonPositions;
    neonPositions.reserve(neons_.size());
    for (const Neon& sign : neons_) {
        // Units that are no venue now keep their light far underground.
        const bool dark = sign.retired || (sign.unit.IsValid() && !UnitIsVenue(sign.unit));
        neonPositions.push_back(dark ? vec3{0.0F, kHiddenDepth, 0.0F} : sign.position);
    }
    const std::vector<float> neonWeights =
        NearestWeights(neonPositions, focus, kNeonLightBudget);
    for (std::size_t index = 0; index < neons_.size(); ++index) {
        const Neon& sign = neons_[index];
        if (sign.lightIndex < points.size()) {
            const bool inspected = selection.building.IsValid() &&
                                   sign.building == selection.building;
            const vec3 color = sign.unit.IsValid() ? UnitColor(sign.unit) : sign.color;
            points[sign.lightIndex].SetPos(neonPositions[index]);
            points[sign.lightIndex].SetColor(
                inspected || sign.retired ? vec3(0.0F) : LinearColor(color) * neon * neonWeights[index]);
        }
    }
    for (std::size_t lamp = 0; lamp < kLampPool; ++lamp) {
        const std::size_t index = lampPoolStart_ + lamp;
        if (index >= points.size()) {
            break;
        }
        if (lamp < litLamps_.size()) {
            points[index].SetPos(litLamps_[lamp].position);
            points[index].SetColor(LinearColor(litLamps_[lamp].color));
        } else {
            points[index].SetPos({0.0F, kHiddenDepth, 0.0F});
            points[index].SetColor(vec3(0.0F));
        }
    }
    // The trains' lights come on at dusk too: the head lamps of the driving
    // ends and the saloons nearest the focus; the rest of each pool waits
    // far under the city.
    const float night = 1.0F - daylight;
    const auto spots = scene.GetSpotLights();
    const auto isBeam = [this](std::size_t index) {
        return index >= trainBeamStart_ && index < trainBeamStart_ + kTrainBeamPool;
    };
    {
        std::vector<vec3> lamps;
        lamps.reserve(trainBeams_.size());
        for (const CarLights& beam : trainBeams_) {
            lamps.push_back(beam.headlamp);
        }
        const std::vector<float> weights = NearestWeights(lamps, focus, kTrainBeamPool);
        std::size_t slot = 0;
        for (std::size_t index = 0; index < trainBeams_.size() && slot < kTrainBeamPool; ++index) {
            if (weights[index] <= 0.0F || night <= 0.0F || trainBeamStart_ + slot >= spots.size()) {
                continue;
            }
            SpotLight& lamp = spots[trainBeamStart_ + slot++];
            lamp.SetPos(trainBeams_[index].headlamp);
            lamp.SetTarget(trainBeams_[index].beamTarget);
            // As bright half way down the beam as the beam was all along
            // before lights fell off with distance.
            const vec3 beam = trainBeams_[index].beamTarget - trainBeams_[index].headlamp;
            lamp.SetIntensity(WorldIntensity(glm::dot(beam, beam) * 0.25F));
            lamp.SetColor(LinearColor(kHeadlampColor) * night * weights[index]);
        }
        for (; slot < kTrainBeamPool && trainBeamStart_ + slot < spots.size(); ++slot) {
            SpotLight& lamp = spots[trainBeamStart_ + slot];
            lamp.SetPos({0.0F, kHiddenDepth, 0.0F});
            lamp.SetTarget({0.0F, kHiddenDepth, 0.0F});
            lamp.SetColor(vec3(0.0F));
        }
        const std::vector<float> saloonWeights = NearestWeights(trainSaloons_, focus, kTrainSaloonPool);
        slot = 0;
        for (std::size_t index = 0; index < trainSaloons_.size() && slot < kTrainSaloonPool; ++index) {
            if (saloonWeights[index] <= 0.0F || night <= 0.0F ||
                trainSaloonStart_ + slot >= points.size()) {
                continue;
            }
            PointLight& lamp = points[trainSaloonStart_ + slot++];
            lamp.SetPos(trainSaloons_[index]);
            lamp.SetColor(LinearColor(kSaloonLampColor) * night * saloonWeights[index]);
        }
        for (; slot < kTrainSaloonPool && trainSaloonStart_ + slot < points.size(); ++slot) {
            points[trainSaloonStart_ + slot].SetPos({0.0F, kHiddenDepth, 0.0F});
            points[trainSaloonStart_ + slot].SetColor(vec3(0.0F));
        }
    }
    // Street lamps come on at dusk. By day they point nowhere, which the
    // renderer skips.
    const vec3 street = LinearColor(kStreetLampColor) * (1.0F - daylight);
    const bool lit = daylight < 1.0F;
    std::vector<vec3> bulbs;
    bulbs.reserve(spots.size());
    for (std::size_t index = 0; index < spots.size(); ++index) {
        // A train's beam is no street lamp: kept out of their budget.
        bulbs.push_back(isBeam(index) ? vec3{0.0F, kHiddenDepth, 0.0F} : spots[index].GetPos());
    }
    const std::vector<float> lampWeights =
        NearestWeights(bulbs, focus, kStreetLampBudget);
    for (std::size_t index = 0; index < spots.size(); ++index) {
        if (isBeam(index)) {
            continue;
        }
        SpotLight& lamp = spots[index];
        const vec3 bulb = bulbs[index];
        lamp.SetColor(street * lampWeights[index]);
        lamp.SetTarget(lit ? vec3{bulb.x, 0.0F, bulb.z} : bulb);
    }
}

}  // namespace mechapunk
