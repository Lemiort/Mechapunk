#include "GameRenderer.hpp"

#include <glad/gl.h>

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <numbers>
#include <exception>
#include <vector>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "ColorSpace.hpp"
#include "Shader.hpp"
#include "SignAds.hpp"
#include "Texture.hpp"
#include "Util.hpp"

namespace mechapunk {

namespace {
// Stops on top of the camera's exposure (EV100 0): the look tuned before PBR.
constexpr float kExposure = 0.0F;
constexpr float kBloomStrength = 0.4F;

struct ShaderStage {
    std::filesystem::path path;
    ShaderType type;
};

std::shared_ptr<Shader> LoadShader(std::initializer_list<ShaderStage> stages) {
    auto shader = std::make_shared<Shader>();
    for (const auto& [path, type] : stages) {
        shader->AddShader(ReadShaderSource(path), type);
    }
    shader->Link();
    return shader;
}

std::shared_ptr<Texture2D> LoadTexture(const std::string& path,
                                       ColorSpace colorSpace) {
    auto texture = std::make_shared<Texture2D>();
    if (!texture->Load(path, colorSpace)) {
        throw std::runtime_error("Unable to load texture " + path);
    }
    return texture;
}

// A surface of one color texture and a finish.
std::shared_ptr<Material> MakeSurface(
    const std::shared_ptr<Shader>& shader, const std::string& colorTexture,
    const std::shared_ptr<Texture2D>& flatNormal, Finish finish) {
    auto material = std::make_shared<Material>(gsl_lite::not_null{shader});
    material->SetBaseColorTexture(LoadTexture(colorTexture, ColorSpace::Srgb));
    material->SetNormalTexture(flatNormal);
    const FinishValues values = ValuesOf(finish);
    material->SetMetallic(values.metallic);
    material->SetRoughness(values.roughness);
    return material;
}
// The scanned texture sets (assets/textures/pbr/<name>_diff, _nor_gl, _arm
// .jpg, Poly Haven, CC0) and the meters each covers, by pattern. A set that
// does not load leaves its pattern plain.
// Hue: brick keeps its mortar, grass its straw and a floor its wood grain;
// the rest show only lightness under the look's colour (fabric its weave).
struct PatternFile {
    Pattern pattern;
    const char* name;
    float meters;
    float hue;
};
constexpr std::array kPatternFiles{
    PatternFile{Pattern::Concrete, "concrete", 2.71F, 0.3F},
    PatternFile{Pattern::Brick, "brick", 2.0F, 1.0F},
    PatternFile{Pattern::Roof, "roof", 2.1F, 0.3F},
    PatternFile{Pattern::Asphalt, "asphalt", 3.0F, 0.0F},
    PatternFile{Pattern::Paving, "paving", 2.0F, 0.3F},
    PatternFile{Pattern::Grass, "grass", 2.0F, 1.0F},
    PatternFile{Pattern::Floor, "floor", 1.7F, 1.0F},
    PatternFile{Pattern::Fabric, "fabric", 0.28F, 0.0F},
};

// The colours of roads and of the land round the city.
constexpr glm::vec3 kRoad{0.17F, 0.17F, 0.19F};
constexpr glm::vec3 kLand{0.13F, 0.13F, 0.14F};

void LoadPatterns(MaterialPalette& palette) {
    std::array<std::optional<PatternTextures>, kPatterns> patterns{};
    std::shared_ptr<Shader> plain;
    std::shared_ptr<Shader> textured;
    try {
        plain = LoadShader({{"shaders/DSGeometryPass.vsh", ShaderType::Vertex},
                            {"shaders/Plain.fsh", ShaderType::Fragment}});
        textured = LoadShader({{"shaders/Textured.vsh", ShaderType::Vertex},
                               {"shaders/Textured.fsh", ShaderType::Fragment}});
        for (const PatternFile& file : kPatternFiles) {
            const std::string stem = std::string("textures/pbr/") + file.name;
            patterns.at(static_cast<std::size_t>(file.pattern)) =
                PatternTextures{.base = LoadTexture(stem + "_diff.jpg", ColorSpace::Srgb),
                                .normal = LoadTexture(stem + "_nor_gl.jpg", ColorSpace::Linear),
                                .arm = LoadTexture(stem + "_arm.jpg", ColorSpace::Linear),
                                .meters = file.meters,
                                .hue = file.hue};
        }
    } catch (const std::exception& error) {
        spdlog::warn("surface textures off: {}", error.what());
        return;
    }
    palette.SetPatterns(std::move(plain), std::move(textured), std::move(patterns));
}

// The posters of the signs (task AG): one texture per poster index in
// SignAds.hpp, made into lit materials by the palette. A file that did not
// load leaves no poster for its index, and its signs keep their glow.
void LoadSignAds(MaterialPalette& palette) {
    std::vector<std::shared_ptr<Texture2D>> posters;
    posters.reserve(kSignAds);
    for (int i = 0; i < kSignAds; ++i) {
        try {
            posters.push_back(LoadTexture(std::string("textures/ads/") + SignAdName(i), ColorSpace::Srgb));
        } catch (const std::exception& error) {
            spdlog::warn("sign ad {} did not load: {}", SignAdName(i), error.what());
            posters.push_back(nullptr);
        }
    }
    palette.SetPosters(std::move(posters));
}

// A 1x1 white texture: the palette's colors are base color factors over it.
std::shared_ptr<Texture2D> WhiteTexture() {
    const std::array<std::uint8_t, 4> pixel{255, 255, 255, 255};
    GLuint texture = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &texture);
    glTextureStorage2D(texture, 1, GL_RGBA8, 1, 1);
    glTextureSubImage2D(texture, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                        pixel.data());
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return std::make_shared<Texture2D>(texture);
}
}  // namespace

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

FinishValues ValuesOf(Finish finish) {
    switch (finish) {
        case Finish::Matte: return {.metallic = 0.0F, .roughness = 0.85F};
        case Finish::Satin: return {.metallic = 0.0F, .roughness = 0.5F};
        case Finish::Gloss: return {.metallic = 0.0F, .roughness = 0.22F};
        case Finish::Metal: return {.metallic = 1.0F, .roughness = 0.3F};
        case Finish::Lacquer: return {.metallic = 0.0F, .roughness = 0.12F};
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

GameRenderer::GameRenderer(int width, int height) {
    meshShader_ = LoadShader({{"shaders/vertexShader.vsh", ShaderType::Vertex},
                              {"shaders/fragmentShader.fsh",
                               ShaderType::Fragment}});
    geometryShader_ =
        LoadShader({{"shaders/DSGeometryPass.vsh", ShaderType::Vertex},
                    {"shaders/DSGeometryPass.fsh", ShaderType::Fragment}});
    stencilShader_ =
        LoadShader({{"shaders/DSStencilPass.vsh", ShaderType::Vertex}});
    pointLightShader_ =
        LoadShader({{"shaders/DSPointLight.vsh", ShaderType::Vertex},
                    {"shaders/DSPointLight.fsh", ShaderType::Fragment}});
    spotLightShader_ =
        LoadShader({{"shaders/DSSpotLight.vsh", ShaderType::Vertex},
                    {"shaders/DSSpotLight.fsh", ShaderType::Fragment}});
    directionalLightShader_ =
        LoadShader({{"shaders/DSDirectionalLight.vsh", ShaderType::Vertex},
                    {"shaders/DSDirectionalLight.fsh", ShaderType::Fragment}});

    toneMapShader_ =
        LoadShader({{"shaders/tonemap.vsh", ShaderType::Vertex},
                    {"shaders/tonemap.fsh", ShaderType::Fragment}});

    bloomDownsampleShader_ =
        LoadShader({{"shaders/fullscreen.vsh", ShaderType::Vertex},
                    {"shaders/bloom_downsample.fsh", ShaderType::Fragment}});
    bloomUpsampleShader_ =
        LoadShader({{"shaders/fullscreen.vsh", ShaderType::Vertex},
                    {"shaders/bloom_upsample.fsh", ShaderType::Fragment}});
    skyShader_ = LoadShader({{"shaders/sky.vsh", ShaderType::Vertex},
                             {"shaders/sky.fsh", ShaderType::Fragment}});
    // The screen-space reflections' march and its additive fold.
    ssrMarchShader_ =
        LoadShader({{"shaders/fullscreen.vsh", ShaderType::Vertex},
                    {"shaders/DSScreenSpaceReflections.fsh", ShaderType::Fragment}});
    ssrFoldShader_ =
        LoadShader({{"shaders/fullscreen.vsh", ShaderType::Vertex},
                    {"shaders/DSAddToLight.fsh", ShaderType::Fragment}});

    particleUpdateShader_ =
        LoadShader({{"shaders/particle_update.vsh", ShaderType::Vertex}});
    particleShader_ =
        LoadShader({{"shaders/rain.vsh", ShaderType::Vertex},
                    {"shaders/rain.gsh", ShaderType::Geometry},
                    {"shaders/rain.fsh", ShaderType::Fragment}});

    gBuffer_ = std::make_shared<GBuffer>(width, height);
    postProcess_ = std::make_shared<PostProcess>(PostProcessResources{
        .toneMapShader = gsl_lite::not_null{toneMapShader_},
        .bloomDownsampleShader = gsl_lite::not_null{bloomDownsampleShader_},
        .bloomUpsampleShader = gsl_lite::not_null{bloomUpsampleShader_},
        .skyShader = gsl_lite::not_null{skyShader_}});
    forwardPipeline_ =
        std::make_unique<ForwardPipeline>(gsl_lite::not_null{meshShader_});
    const auto passMaterial = [](const std::shared_ptr<Shader>& shader) {
        return gsl_lite::not_null{std::make_shared<Material>(
            gsl_lite::not_null{shader})};
    };
    deferredPipeline_ =
        std::make_unique<DeferredPipeline>(DeferredPipelineResources{
            .gBuffer = gsl_lite::not_null{gBuffer_},
            .geometryShader = gsl_lite::not_null{geometryShader_},
            .stencilShader = gsl_lite::not_null{stencilShader_},
            .pointLightShader = gsl_lite::not_null{pointLightShader_},
            .spotLightShader = gsl_lite::not_null{spotLightShader_},
            .directionalLightShader =
                gsl_lite::not_null{directionalLightShader_},
            .postProcess = gsl_lite::not_null{postProcess_},
            .stencilMaterial = passMaterial(stencilShader_),
            .pointLightMaterial = passMaterial(pointLightShader_),
            .spotLightMaterial = passMaterial(spotLightShader_),
            .directionalLightMaterial =
                passMaterial(directionalLightShader_),
            .ssrMarchShader = ssrMarchShader_,
            .ssrFoldShader = ssrFoldShader_});
    // Filmic: bright neon and lamps roll off instead of clipping flat.
    postProcess_->SetToneMapping(
        {.op = ToneMapOperator::Aces, .exposure = kExposure});
    // Neon and bulbs shine above 1 and spill a soft halo.
    postProcess_->SetBloom({.strength = kBloomStrength});
    // Screen-space reflections: the glass towers, the metal and, while it
    // rains, the streets mirror what stands around them; the march reaches
    // the street-to-tower span, and the roughness gate (the engine's
    // defaults: full at 0.45, none at 0.75) keeps matte surfaces out.
    deferredPipeline_->SetScreenSpaceReflections(
        ScreenSpaceReflectionSettings{.enabled = true,
                                      .maxSteps = 128,
                                      .maxDistance = 80.0F,
                                      .stepScale = 4.0F});

    const auto flatNormal = LoadTexture("textures/normal_up.jpg", ColorSpace::Linear);
    const auto surface = [&](const char* texture, Finish finish = Finish::Matte) {
        return MakeSurface(meshShader_, texture, flatNormal, finish);
    };
    assets_.ground = surface("textures/mp_ground.png");
    assets_.street = surface("textures/mp_street.png");
    assets_.habitat = surface("textures/mp_habitat.png");
    assets_.workplace = surface("textures/mp_workplace.png");
    assets_.tower = surface("textures/mp_tower.png");
    assets_.robot = surface("textures/mp_robot.png", Finish::Satin);
    assets_.highlight = surface("textures/mp_highlight.png");
    assets_.palette =
        std::make_unique<MaterialPalette>(meshShader_, WhiteTexture(), flatNormal);
    LoadPatterns(*assets_.palette);
    LoadSignAds(*assets_.palette);
    assets_.road = assets_.palette->Get(kRoad, Finish::Matte, Pattern::Asphalt);
    assets_.land = assets_.palette->Get(kLand, Finish::Matte, Pattern::Concrete);
    try {
        assets_.windows = std::make_unique<InteriorWindowLook>(
            meshShader_,
            LoadShader({{"shaders/InteriorWindow.vsh", ShaderType::Vertex},
                        {"shaders/InteriorWindow.fsh", ShaderType::Fragment}}),
            // Read as stored: the window shader works in screen colours
            // and converts what it writes to linear light.
            LoadTexture("textures/interiors.png", ColorSpace::Linear), flatNormal);
    } catch (const std::exception& error) {
        spdlog::warn("interior windows off: {}", error.what());
    }
    assets_.cube = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground},
                                          "models/cube.obj");
    assets_.plane = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground},
                                           "models/normal_plane.obj");
    assets_.sphere = std::make_unique<Mesh>(
        gsl_lite::not_null{assets_.robot}, "models/normal_geosphere.obj");
}

GameRenderer::~GameRenderer() = default;

std::unique_ptr<RainEffect> GameRenderer::MakeRain(float unitsPerMeter) const {
    return std::make_unique<RainEffect>(particleUpdateShader_, particleShader_,
                                        unitsPerMeter);
}

void GameRenderer::Resize(int width, int height) {
    if (width > 0 && height > 0) {
        gBuffer_->Resize(width, height);
        glViewport(0, 0, width, height);
    }
}

void GameRenderer::Render(const Scene& scene, const RenderQueue& queue,
                          const Camera& camera) {
    const SceneView view = scene.CreateView(camera, queue);
    deferredPipeline_->Render(view, *forwardPipeline_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

}  // namespace mechapunk
