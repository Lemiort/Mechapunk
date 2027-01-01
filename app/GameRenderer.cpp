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
#include "FacadeLook.hpp"
#include "FacadeTiles.hpp"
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
    PatternFile{Pattern::Wood, 1.0F, 0.5F},
    PatternFile{Pattern::Cardboard, 0.5F, 1.0F},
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
    // The same wood; the shader turns its grain up. REQ-360
    patterns.at(static_cast<std::size_t>(Pattern::WoodUpright)) = patterns.at(static_cast<std::size_t>(Pattern::Wood));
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

// REQ-222
GameRenderer::GameRenderer(int width, int height, const BootAssets* prepared)
    : width_(width), height_(height), prepared_(prepared) {}

// REQ-224
std::vector<GameRenderer::GlStep> GameRenderer::GlSteps() {
    return {
        {.label = "Compiling shaders and building pipelines",
         .run =
             [this] {
                 outline_ = std::make_unique<SelectionOutline>();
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

                 gBuffer_ = std::make_shared<GBuffer>(width_, height_);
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
                 // rains, the streets mirror what stands around them. The march
                 // reflects out to a kilometre, so towers and buildings mirror at
                 // aerial range; it steps in pixel-sized increments, so a step grows
                 // with distance and thin things (lampposts, wires, railings) can be
                 // missed - the settings screen exposes the step size and the
                 // step count (the shader stops the march at 128 steps), and at very
                 // high window resolutions the player raises them to restore
                 // coverage. The roughness gate lets only glass, polished metal and
                 // wet streets mirror (Finish.hpp).
                 // REQ-202
                 deferredPipeline_->SetScreenSpaceReflections(
                     ScreenSpaceReflectionSettings{.enabled = true,
                                                   .maxSteps = 128,
                                                   .maxDistance = 1000.0F,
                                                   .roughnessStart = kMirrorWhole,
                                                   .roughnessEnd = kMirrorNone,
                                                   .thickness = 0.05F,
                                                   .stepScale = 12.0F});
             }},
        {.label = "Uploading textures and materials",
         .run =
             [this] {
                 // The flat normal every surface leans on: the boot's decoded image when
                 // the boot prepared it, else the synchronous load. Required: a store that
                 // lacks it throws as today's LoadTexture does, and the boot ends on it.
                 const std::shared_ptr<Texture2D> flatNormal =
                     prepared_ == nullptr
                         ? LoadTexture(kFlatNormal, ColorSpace::Linear)
                         : PreparedTexture(prepared_->flatNormal, kFlatNormal);
                 // The seven surfaces in the order of kSurfaceTextures: the ground, the
                 // streets, the habitats, the workplaces, the towers, the robots - satin,
                 // worn by use - and the highlight.
                 const auto surface = [&](const char* texture, Finish finish = Finish::Matte) {
                     return MakeSurface(meshShader_, texture, flatNormal, finish, prepared_);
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
                 LoadPatterns(*assets_.palette, prepared_);
                 LoadSignAds(*assets_.palette, prepared_);
                 assets_.road = assets_.palette->Get(kRoad, Finish::Matte, Pattern::Asphalt);
                 assets_.land = assets_.palette->Get(kLand, Finish::Matte, Pattern::Concrete);
                 // The window panes with a room behind them; null when the shader or the
                 // room atlas did not load, and panes are drawn as plain glass. The atlas
                 // is the boot's decoded image when the boot prepared it, else the
                 // synchronous load, read as stored: the window shader works in screen
                 // colours and converts what it writes to linear light. A prepared store
                 // that lacks the atlas skips the look without a second warning - the
                 // loss drew its warning when the failure landed.
                 if (prepared_ == nullptr || prepared_->interiors) {
                     try {
                         // REQ-319: without its picture a hall is drawn as rooms.
                         std::shared_ptr<Texture2D> halls;
                         if (prepared_ == nullptr) {
                             try {
                                 halls = LoadTexture(kHallsAtlas, ColorSpace::Linear);
                             } catch (const std::exception& error) {
                                 spdlog::warn("painted halls off: {}", error.what());
                             }
                         } else if (prepared_->halls) {
                             halls = PreparedTexture(prepared_->halls, kHallsAtlas);
                         }
                         assets_.windows = std::make_unique<InteriorWindowLook>(
                             meshShader_,
                             LoadShader({{"shaders/InteriorWindow.vsh", ShaderType::Vertex},
                                         {"shaders/InteriorWindow.fsh", ShaderType::Fragment}}),
                             prepared_ == nullptr
                                 ? LoadTexture(kInteriorsAtlas, ColorSpace::Linear)
                                 : PreparedTexture(prepared_->interiors, kInteriorsAtlas),
                             flatNormal, std::move(halls));
                     } catch (const std::exception& error) {
                         spdlog::warn("interior windows off: {}", error.what());
                     }
                 }
                 // REQ-289: a file that did not load drew its warning then.
                 if (prepared_ != nullptr && prepared_->facades.Whole() && assets_.windows != nullptr) {
                     try {
                         assets_.facades = std::make_shared<FacadeLook>(meshShader_, prepared_->facades,
                                                                        assets_.windows->Atlas());
                     } catch (const std::exception& error) {
                         spdlog::warn("simple buildings off: {}", error.what());
                     }
                 }
             }},
        {.label = "Building primitive meshes",
         .run =
             [this] {
                 // The three primitives in the order of kPrimitiveModels: the cube and
                 // the plane wear the ground, the sphere the robot's satin.
                 assets_.cube = PrimitiveMesh(assets_.ground, kPrimitiveModels[0], prepared_);
                 assets_.plane = PrimitiveMesh(assets_.ground, kPrimitiveModels[1], prepared_);
                 assets_.sphere = PrimitiveMesh(assets_.robot, kPrimitiveModels[2], prepared_);
             }},
    };
}

GameRenderer::~GameRenderer() = default;

// The settings screen's collection, applied whole: NEE spreads it
// over the renderer's three pipelines - the march and the shadows on the
// deferred pipeline, the bloom and the tone mapping on the post process.
// REQ-265
void GameRenderer::SetRenderSettings(const RenderSettings& settings) {
    ApplyRenderSettings(settings, *deferredPipeline_, *forwardPipeline_,
                        *postProcess_);
}

std::unique_ptr<RainEffect> GameRenderer::MakeRain(float unitsPerMeter) const {
    return std::make_unique<RainEffect>(particleUpdateShader_, particleShader_,
                                        unitsPerMeter);
}

// REQ-294
void GameRenderer::LoadFacades() {
    if (assets_.windows == nullptr) {
        return;
    }
    const std::string directory{kFacadeDirectory};
    FacadeFiles files;
    if (auto tiles = ReadTileCatalogue(directory + "facades.json")) {
        files.catalogue = *std::move(tiles);
    } else {
        spdlog::warn("simple buildings off: {}", tiles.error());
        return;
    }
    files.base = DecodeImage(directory + "facades_base.png", ColorSpace::Srgb);
    files.surface = DecodeImage(directory + "facades_surface.png", ColorSpace::Linear);
    files.panes = DecodeImage(directory + "facades_panes.png", ColorSpace::Linear);
    if (!files.Whole()) {
        spdlog::warn("simple buildings off: a facade picture did not load");
        return;
    }
    try {
        assets_.facades = std::make_shared<FacadeLook>(meshShader_, files, assets_.windows->Atlas());
    } catch (const std::exception& error) {
        spdlog::warn("simple buildings off: {}", error.what());
    }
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
    // How far behind a surface the reflections' march must be to count as
    // hidden is a window depth, which a world distance turns into through
    // the near plane. The shader's own value suits a near plane of 0.2 and
    // up; at this city's scale (20 m to a unit) it let rays pass 5 to 10 m
    // behind what they met, and the hits seen from close up were
    // refused. Half the near plane holds it at half the march's thickness.
    // REQ-202
    constexpr float kDepthSlackPerNear = 0.5F;
    ssrMarchShader_->Use();
    glUniform1f(ssrMarchShader_->GetUniformLocation("depthBiasScale"),
                kDepthSlackPerNear * camera.GetZNear());
    deferredPipeline_->Render(view, *forwardPipeline_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void GameRenderer::Outline(std::span<const InstanceGroupCommand> crowds, std::span<const MeshRenderCommand> meshes,
                           const Camera& camera) {
    outline_->Draw(crowds, meshes, camera, gBuffer_->GetDepthTexture(), gBuffer_->GetWidth(), gBuffer_->GetHeight());
}

}  // namespace mechapunk
