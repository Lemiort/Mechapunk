#include "GameRenderer.hpp"

#include <glad/gl.h>

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <numbers>
#include <exception>
#include <optional>
#include <vector>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "BootAssets.hpp"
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

// One texture from what the boot prepared: the decode ran on a loader
// worker, the upload happens here on the render thread. Required - a store
// that lacks it throws as today's LoadTexture does, and the boot ends on
// it, as the throw has always ended it.
std::shared_ptr<Texture2D> PreparedTexture(const std::optional<DecodedImage>& image,
                                           const std::string& path) {
    if (!image) {
        throw std::runtime_error("Unable to load texture " + path);
    }
    return std::make_shared<Texture2D>(*image);
}

// A surface texture by path: the boot's decoded image when the boot
// prepared it, else the synchronous load, exactly as today.
std::shared_ptr<Texture2D> SurfaceTexture(const BootAssets* prepared,
                                          const std::string& path) {
    if (prepared == nullptr) {
        return LoadTexture(path, ColorSpace::Srgb);
    }
    const auto found = prepared->surfaces.find(path);
    if (found == prepared->surfaces.end()) {
        throw std::runtime_error("Unable to load texture " + path);
    }
    return std::make_shared<Texture2D>(found->second);
}

// A surface of one color texture and a finish.
std::shared_ptr<Material> MakeSurface(
    const std::shared_ptr<Shader>& shader, const std::string& colorTexture,
    const std::shared_ptr<Texture2D>& flatNormal, Finish finish,
    const BootAssets* prepared) {
    auto material = std::make_shared<Material>(gsl_lite::not_null{shader});
    material->SetBaseColorTexture(SurfaceTexture(prepared, colorTexture));
    material->SetNormalTexture(flatNormal);
    const FinishValues values = ValuesOf(finish);
    material->SetMetallic(values.metallic);
    material->SetRoughness(values.roughness);
    return material;
}

// One primitive mesh: the boot's imported ModelData when the boot prepared
// it, else the synchronous import, exactly as today. Required - the city
// cannot be drawn without it: a store that lacks it throws as today's
// LoadModelData does, and the boot ends on it.
std::unique_ptr<Mesh> PrimitiveMesh(const std::shared_ptr<Material>& material,
                                    const std::string& path,
                                    const BootAssets* prepared) {
    if (prepared == nullptr) {
        return std::make_unique<Mesh>(gsl_lite::not_null{material}, path);
    }
    const auto found = prepared->models.find(path);
    if (found == prepared->models.end()) {
        throw std::runtime_error("Unable to load mesh model: " + path);
    }
    return std::make_unique<Mesh>(gsl_lite::not_null{material}, found->second);
}

// The scanned texture sets (assets/textures/pbr/<stem>_diff, _nor_gl, _arm
// .jpg, Poly Haven, CC0): one row per stem of kPatternStems, in the order of
// that array, with the meters each covers and how much of its hue shows -
// the stems themselves live there, the one source of truth the boot enqueues
// by. A set whose maps do not all decode leaves its pattern plain.
// Hue: brick keeps its mortar, grass its straw and a floor its wood grain;
// the rest show only lightness under the look's colour (fabric its weave).
struct PatternFile {
    Pattern pattern;
    float meters;
    float hue;
};
constexpr std::array kPatternFiles{
    PatternFile{Pattern::Concrete, 2.71F, 0.3F},
    PatternFile{Pattern::Brick, 2.0F, 1.0F},
    PatternFile{Pattern::Roof, 2.1F, 0.3F},
    PatternFile{Pattern::Asphalt, 3.0F, 0.0F},
    PatternFile{Pattern::Paving, 2.0F, 0.3F},
    PatternFile{Pattern::Grass, 2.0F, 1.0F},
    PatternFile{Pattern::Floor, 1.7F, 1.0F},
    PatternFile{Pattern::Fabric, 0.28F, 0.0F},
};
static_assert(kPatternFiles.size() == kPatternStems.size(),
              "the pattern table has one row per prepared stem, in its order");

// The colours of roads and of the land round the city.
constexpr glm::vec3 kRoad{0.17F, 0.17F, 0.19F};
constexpr glm::vec3 kLand{0.13F, 0.13F, 0.14F};

void LoadPatterns(MaterialPalette& palette, const BootAssets* prepared) {
    std::array<std::optional<PatternTextures>, kPatterns> patterns{};
    std::shared_ptr<Shader> plain;
    std::shared_ptr<Shader> textured;
    try {
        plain = LoadShader({{"shaders/DSGeometryPass.vsh", ShaderType::Vertex},
                            {"shaders/Plain.fsh", ShaderType::Fragment}});
        textured = LoadShader({{"shaders/Textured.vsh", ShaderType::Vertex},
                               {"shaders/Textured.fsh", ShaderType::Fragment}});
        if (prepared == nullptr) {
            // Today's single catch: any map's failure switches every pattern
            // off, so the loop loads every file or the palette stays plain.
            for (std::size_t i = 0; i < kPatternFiles.size(); ++i) {
                const PatternFile& file = kPatternFiles[i];
                const std::string stem = std::string("textures/pbr/") + kPatternStems[i];
                patterns.at(static_cast<std::size_t>(file.pattern)) =
                    PatternTextures{.base = LoadTexture(stem + "_diff.jpg", ColorSpace::Srgb),
                                    .normal = LoadTexture(stem + "_nor_gl.jpg", ColorSpace::Linear),
                                    .arm = LoadTexture(stem + "_arm.jpg", ColorSpace::Linear),
                                    .meters = file.meters,
                                    .hue = file.hue};
            }
        } else {
            // The boot decoded the maps on its workers: a set wears them when
            // all three decoded, and one missing map leaves just that pattern
            // plain instead of switching every pattern off. The loss already
            // drew its warning when the failure landed.
            for (std::size_t i = 0; i < kPatternFiles.size(); ++i) {
                const PatternFile& file = kPatternFiles[i];
                const auto set = prepared->patterns.find(kPatternStems[i]);
                if (set == prepared->patterns.end() || !set->second.base ||
                    !set->second.normal || !set->second.arm) {
                    continue;
                }
                patterns.at(static_cast<std::size_t>(file.pattern)) =
                    PatternTextures{.base = std::make_shared<Texture2D>(*set->second.base),
                                    .normal = std::make_shared<Texture2D>(*set->second.normal),
                                    .arm = std::make_shared<Texture2D>(*set->second.arm),
                                    .meters = file.meters,
                                    .hue = file.hue};
            }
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
void LoadSignAds(MaterialPalette& palette, const BootAssets* prepared) {
    std::vector<std::shared_ptr<Texture2D>> posters;
    posters.reserve(kSignAds);
    for (int i = 0; i < kSignAds; ++i) {
        if (prepared != nullptr) {
            // The boot decoded the poster on a worker; a store that lacks it
            // degrades as the catch below does. The loss already drew its
            // warning when the failure landed.
            const auto poster = prepared->posters.find(i);
            posters.push_back(poster == prepared->posters.end()
                                  ? nullptr
                                  : std::make_shared<Texture2D>(poster->second));
            continue;
        }
        try {
            posters.push_back(LoadTexture(std::string(kPosterDirectory) + SignAdName(i), ColorSpace::Srgb));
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
        case Finish::Lacquer: return {.metallic = 0.0F, .roughness = 0.3F};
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

GameRenderer::GameRenderer(int width, int height, const BootAssets* prepared) {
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

    // The flat normal every surface leans on: the boot's decoded image when
    // the boot prepared it, else the synchronous load. Required: a store that
    // lacks it throws as today's LoadTexture does, and the boot ends on it.
    const std::shared_ptr<Texture2D> flatNormal =
        prepared == nullptr
            ? LoadTexture(kFlatNormal, ColorSpace::Linear)
            : PreparedTexture(prepared->flatNormal, kFlatNormal);
    // The seven surfaces in the order of kSurfaceTextures: the ground, the
    // streets, the habitats, the workplaces, the towers, the robots - satin,
    // worn by use - and the highlight.
    const auto surface = [&](const char* texture, Finish finish = Finish::Matte) {
        return MakeSurface(meshShader_, texture, flatNormal, finish, prepared);
    };
    assets_.ground = surface(kSurfaceTextures[0]);
    assets_.street = surface(kSurfaceTextures[1]);
    assets_.habitat = surface(kSurfaceTextures[2]);
    assets_.workplace = surface(kSurfaceTextures[3]);
    assets_.tower = surface(kSurfaceTextures[4]);
    assets_.robot = surface(kSurfaceTextures[5], Finish::Satin);
    assets_.highlight = surface(kSurfaceTextures[6]);
    assets_.palette =
        std::make_unique<MaterialPalette>(meshShader_, WhiteTexture(), flatNormal);
    LoadPatterns(*assets_.palette, prepared);
    LoadSignAds(*assets_.palette, prepared);
    assets_.road = assets_.palette->Get(kRoad, Finish::Matte, Pattern::Asphalt);
    assets_.land = assets_.palette->Get(kLand, Finish::Matte, Pattern::Concrete);
    // The window panes with a room behind them; null when the shader or the
    // room atlas did not load, and panes are drawn as plain glass. The atlas
    // is the boot's decoded image when the boot prepared it, else the
    // synchronous load, read as stored: the window shader works in screen
    // colours and converts what it writes to linear light. A prepared store
    // that lacks the atlas skips the look without a second warning - the
    // loss drew its warning when the failure landed.
    if (prepared == nullptr || prepared->interiors) {
        try {
            assets_.windows = std::make_unique<InteriorWindowLook>(
                meshShader_,
                LoadShader({{"shaders/InteriorWindow.vsh", ShaderType::Vertex},
                            {"shaders/InteriorWindow.fsh", ShaderType::Fragment}}),
                prepared == nullptr
                    ? LoadTexture(kInteriorsAtlas, ColorSpace::Linear)
                    : PreparedTexture(prepared->interiors, kInteriorsAtlas),
                flatNormal);
        } catch (const std::exception& error) {
            spdlog::warn("interior windows off: {}", error.what());
        }
    }
    // The three primitives in the order of kPrimitiveModels: the cube and
    // the plane wear the ground, the sphere the robot's satin.
    assets_.cube = PrimitiveMesh(assets_.ground, kPrimitiveModels[0], prepared);
    assets_.plane = PrimitiveMesh(assets_.ground, kPrimitiveModels[1], prepared);
    assets_.sphere = PrimitiveMesh(assets_.robot, kPrimitiveModels[2], prepared);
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
