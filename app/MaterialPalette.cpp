// The material palette of the game's surfaces: what a finish is in NEE's
// metallic-roughness model, the colour conversions and light values the
// palette lights with, and the shared surfaces it caches and glows.
#include "GameRenderer.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "ColorSpace.hpp"
#include "Shader.hpp"
#include "Texture.hpp"

namespace mechapunk {

glm::vec3 LinearColor(glm::vec3 color) {
    const float strongest = std::max({color.r, color.g, color.b});
    const float scale = strongest > 1.0F ? strongest : 1.0F;
    const auto channel = [scale](float value) {
        return SrgbToLinear(std::clamp(value / scale, 0.0F, 1.0F)) * scale;
    };
    return {channel(color.r), channel(color.g), channel(color.b)};
}

namespace {
// The game's colours were tuned on a renderer that lit them as written; in
// linear light its dark paints (0.1 to 0.3) lose about 1.3 stops, which the
// lights give back, so lit surfaces show about as bright as before while
// the sky and glowing surfaces keep theirs.
constexpr float kPaintGain = 2.5F;
}  // namespace

Illuminance LightOn(float shown) {
    return Illuminance{shown * kPaintGain * std::numbers::pi_v<float>};
}

LuminousIntensity WorldIntensity(float shown) {
    return LuminousIntensity{shown * kPaintGain * std::numbers::pi_v<float>};
}

// REQ-204
FinishValues ValuesOf(Finish finish) {
    switch (finish) {
        case Finish::Matte: return {.metallic = 0.0F, .roughness = 0.85F};
        case Finish::Satin: return {.metallic = 0.0F, .roughness = 0.5F};
        case Finish::Gloss: return {.metallic = 0.0F, .roughness = 0.22F};
        case Finish::Metal: return {.metallic = 1.0F, .roughness = 0.3F};
        case Finish::Lacquer: return {.metallic = 0.0F, .roughness = 0.3F};
        // NEE has no clearcoat: a share of metal stands in for it, lifting
        // the reflection seen head-on from 4% to about a quarter.
        case Finish::CarPaint: return {.metallic = 0.25F, .roughness = 0.2F};
    }
    return {};
}

MaterialPalette::MaterialPalette(std::shared_ptr<Shader> shader,
                                 std::shared_ptr<Texture2D> white,
                                 std::shared_ptr<Texture2D> flatNormal)
    : shader_(std::move(shader)),
      white_(std::move(white)),
      flatNormal_(std::move(flatNormal)) {}

namespace {
// Colors are shared at 8 bits per channel, and by finish.
std::uint32_t ColorKey(glm::vec3 color, Finish finish = Finish::Matte) {
    const auto channel = [](float value) {
        return static_cast<std::uint32_t>(std::clamp(value, 0.0F, 1.0F) * 255.0F);
    };
    return (static_cast<std::uint32_t>(finish) << 24U) | (channel(color.r) << 16U) |
           (channel(color.g) << 8U) | channel(color.b);
}
// Bit 27, between the finish and the pattern.
std::uint32_t ShelterKey(Shelter shelter) {
    return shelter == Shelter::Indoors ? (1U << 27U) : 0U;
}
}  // namespace

void MaterialPalette::SetPatterns(std::shared_ptr<Shader> plain, std::shared_ptr<Shader> textured,
                                  std::array<std::optional<PatternTextures>, kPatterns> patterns) {
    plain_ = std::move(plain);
    textured_ = std::move(textured);
    patterns_ = std::move(patterns);
}

void MaterialPalette::SetTiling(Material& material, Pattern pattern, Shelter shelter) const {
    const float meters = patterns_.at(static_cast<std::size_t>(pattern))->meters;
    const float hue = patterns_.at(static_cast<std::size_t>(pattern))->hue;
    // Floors and upholstery are indoors: rain never wets them.
    const bool indoors = shelter == Shelter::Indoors || pattern == Pattern::Floor || pattern == Pattern::Fabric;
    const float outdoors = indoors ? 0.0F : 1.0F;
    material.SetVector("tiling", glm::vec4{1.0F / (meters * unitsPerMeter_), hue, outdoors, 0.0F});
}

void MaterialPalette::SetWetness(float wetness) const {
    // No material sets it: each program keeps the value for every draw.
    for (const auto& shader : {plain_, textured_}) {
        if (shader != nullptr) {
            shader->Use();
            glUniform1f(shader->GetUniformLocation("wetness"), wetness);
        }
    }
}

void MaterialPalette::SetUnitsPerMeter(float unitsPerMeter) {
    unitsPerMeter_ = unitsPerMeter;
    for (const auto& [material, pattern, shelter] : patterned_) {
        SetTiling(*material, pattern, shelter);
    }
}

std::shared_ptr<Material> MaterialPalette::Make(glm::vec3 color, Finish finish, Pattern pattern,
                                                Shelter shelter) {
    auto material = std::make_shared<Material>(gsl_lite::not_null{shader_});
    material->SetBaseColorTexture(white_);
    material->SetBaseColor(glm::vec4{LinearColor(glm::clamp(color, 0.0F, 1.0F)), 1.0F});
    material->SetNormalTexture(flatNormal_);
    const FinishValues values = ValuesOf(finish);
    material->SetMetallic(values.metallic);
    material->SetRoughness(values.roughness);
    if (plain_ != nullptr) {
        material->SetGeometryPassShader(plain_);
        material->SetVector("shelter", glm::vec4{shelter == Shelter::Indoors ? 0.0F : 1.0F});
    }
    const auto& textures = patterns_.at(static_cast<std::size_t>(pattern));
    if (pattern != Pattern::None && textures.has_value() && textured_ != nullptr) {
        material->SetBaseColorTexture(textures->base);
        material->SetNormalTexture(textures->normal);
        material->SetMetallicRoughnessTexture(textures->arm);
        material->SetOcclusionTexture(textures->arm);
        material->SetGeometryPassShader(textured_);
        SetTiling(*material, pattern, shelter);
        patterned_.emplace_back(material, pattern, shelter);
    }
    return material;
}

std::shared_ptr<const Material> MaterialPalette::Get(glm::vec3 color, Finish finish, Pattern pattern,
                                                     Shelter shelter) {
    const std::uint32_t key = ColorKey(color, finish) | ShelterKey(shelter) |
                              (static_cast<std::uint32_t>(pattern) << 28U);
    auto found = cache_.find(key);
    if (found == cache_.end()) {
        found = cache_.emplace(key, Make(color, finish, pattern, shelter)).first;
    }
    return found->second;
}

std::shared_ptr<const Material> MaterialPalette::GetGlowing(glm::vec3 color,
                                                            glm::vec3 emissive,
                                                            Finish finish, Shelter shelter) {
    // Emissive colors may pass 1: the key keeps their hue at 8 bits and their
    // strength apart.
    const float strength = std::max({emissive.r, emissive.g, emissive.b, 1.0F});
    const auto key = std::make_pair(ColorKey(color, finish) | ShelterKey(shelter),
                                    ColorKey(emissive / strength) ^
                                        (static_cast<std::uint32_t>(strength * 16.0F) << 24U));
    auto found = glowing_.find(key);
    if (found == glowing_.end()) {
        Glowing glowing{.material = Make(color, finish, Pattern::None, shelter), .emissive = LinearColor(emissive)};
        glowing.material->SetEmissiveColor(glowing.emissive * glow_);
        found = glowing_.emplace(key, std::move(glowing)).first;
    }
    return found->second.material;
}

// How strongly a poster glows in its own colours at night (task AG).
constexpr float kPosterGlow = 1.0F;

void MaterialPalette::SetGlow(float glow) {
    if (glow == glow_) {
        return;
    }
    glow_ = glow;
    for (auto& [key, glowing] : glowing_) {
        glowing.material->SetEmissiveColor(glowing.emissive * glow_);
    }
    for (auto& material : posters_) {
        if (material != nullptr) {
            material->SetEmissiveColor(glm::vec3{kPosterGlow * glow_});
        }
    }
}

// REQ-217
void MaterialPalette::SetPosters(std::vector<std::shared_ptr<Texture2D>> posters) {
    for (std::shared_ptr<Texture2D>& texture : posters) {
        if (texture == nullptr) {
            posters_.push_back(nullptr);
            continue;
        }
        auto material = std::make_shared<Material>(gsl_lite::not_null{shader_});
        material->SetBaseColorTexture(texture);
        material->SetBaseColor(glm::vec4{1.0F});
        material->SetNormalTexture(flatNormal_);
        material->SetMetallic(0.0F);
        material->SetRoughness(0.4F);
        // The poster is its own light: a backlit panel glowing in its colours.
        material->SetEmissiveTexture(texture);
        material->SetEmissiveColor(glm::vec3{kPosterGlow});
        if (plain_ != nullptr) {
            material->SetGeometryPassShader(plain_);
            material->SetVector("shelter", glm::vec4{1.0F});  // out in the rain
        }
        posters_.push_back(std::move(material));
    }
}

std::shared_ptr<const Material> MaterialPalette::GetPoster(int index) const {
    return index >= 0 && index < static_cast<int>(posters_.size())
               ? posters_.at(static_cast<std::size_t>(index))
               : nullptr;
}

}  // namespace mechapunk
