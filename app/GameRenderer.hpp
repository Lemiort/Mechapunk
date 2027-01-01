#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <span>
#include <string>
#include <tuple>

#include "Camera.hpp"
#include "DebugRenderer.hpp"
#include "DeferredPipeline.hpp"
#include "Finish.hpp"
#include "FacadeLook.hpp"
#include "ForwardPipeline.hpp"
#include "GBuffer.hpp"
#include "InteriorWindowLook.hpp"
#include "Material.hpp"
#include "Mesh.hpp"
#include "PhotometricUnits.hpp"
#include "PostProcess.hpp"
#include "Rain.hpp"
#include "RenderQueue.hpp"
#include "RenderSettings.hpp"
#include "Scene.hpp"
#include "SelectionOutline.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "mechapunk/sim/City.hpp"

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

// What the boot prepared on NEE's loader workers (BootAssets.hpp): the
// renderer uploads its textures from these decoded images and builds its
// primitives from their ModelData. Forward-declared here - this header is
// included widely and the constructor only needs the pointer; the .cpp that
// consumes the store includes BootAssets.hpp.
struct BootAssets;

// The game's colours are written as they show on screen (sRGB); NEE lights in
// linear light. A colour in linear light; one brighter than 1, a light's
// strength, keeps its strongest channel and only its hue is converted.
[[nodiscard]] glm::vec3 LinearColor(glm::vec3 color);

// NEE's lights are physical: a white surface facing a light of E lux shows
// E / pi (Lambert). The game's light values say how bright a white surface
// facing the light shows, so they reach NEE times pi.
// The illuminance of a directional light whose colour is that brightness.
[[nodiscard]] Illuminance LightOn(float shown);
// The intensity of a point or spot light that makes a white surface one world
// unit away show `shown`: the inverse square runs over world units.
[[nodiscard]] LuminousIntensity WorldIntensity(float shown);

// What a finish is in NEE's metallic-roughness model.
struct FinishValues {
    float metallic{0.0F};
    float roughness{0.85F};
};
[[nodiscard]] FinishValues ValuesOf(Finish finish);

// A pattern's textures (Finish.hpp) and how many meters one covers.
struct PatternTextures {
    std::shared_ptr<Texture2D> base;    // sRGB
    std::shared_ptr<Texture2D> normal;  // GL normal map
    std::shared_ptr<Texture2D> arm;     // occlusion, roughness, metal
    float meters{2.0F};
    // How much of the texture's own hue shows over the surface's colour.
    float hue{1.0F};
};

// Indoors stays dry in the rain.
enum class Shelter : std::uint8_t { Outdoors, Indoors };

// Surfaces of a colour, a finish and a pattern, made on first use and shared.
class MaterialPalette {
public:
    MaterialPalette(std::shared_ptr<Shader> shader,
                    std::shared_ptr<Texture2D> white,
                    std::shared_ptr<Texture2D> flatNormal);
    // Plain surfaces drawn with `plain` (shaders/Plain.fsh), which wets
    // them in the rain; patterns with `textured` (shaders/Textured.vsh and
    // .fsh); a pattern without textures is drawn plain.
    void SetPatterns(std::shared_ptr<Shader> plain, std::shared_ptr<Shader> textured,
                     std::array<std::optional<PatternTextures>, kPatterns> patterns);
    // How many world units make a meter: patterns are drawn at their size.
    void SetUnitsPerMeter(float unitsPerMeter);
    // How wet the city is from rain, 0 dry to 1 soaked: every surface not
    // indoors turns darker and glossy, most where it faces the sky.
    void SetWetness(float wetness) const;
    [[nodiscard]] std::shared_ptr<const Material> Get(glm::vec3 color,
                                                      Finish finish = Finish::Matte,
                                                      Pattern pattern = Pattern::None,
                                                      Shelter shelter = Shelter::Outdoors);
    // A surface of `color` that also gives off light of `emissive`, such as
    // a neon tube, a screen or a lit window. Every glowing surface is scaled
    // by the glow set with SetGlow.
    [[nodiscard]] std::shared_ptr<const Material> GetGlowing(glm::vec3 color,
                                                             glm::vec3 emissive,
                                                             Finish finish = Finish::Gloss,
                                                             Shelter shelter = Shelter::Outdoors);
    // How strongly glowing surfaces shine, 1 at night.
    void SetGlow(float glow);
    // The posters of the signs (task AG), one per poster index in SignAds.hpp;
    // each is drawn lit in its own colours. A null texture leaves no poster.
    void SetPosters(std::vector<std::shared_ptr<Texture2D>> posters);
    [[nodiscard]] std::shared_ptr<const Material> GetPoster(int index) const;

private:
    struct Glowing {
        std::shared_ptr<Material> material;
        glm::vec3 emissive;
    };
    [[nodiscard]] std::shared_ptr<Material> Make(glm::vec3 color, Finish finish,
                                                 Pattern pattern, Shelter shelter);
    void SetTiling(Material& material, Pattern pattern, Shelter shelter) const;

    std::shared_ptr<Shader> shader_;
    std::shared_ptr<Texture2D> white_;
    std::shared_ptr<Texture2D> flatNormal_;
    std::shared_ptr<Shader> plain_;
    std::shared_ptr<Shader> textured_;
    std::array<std::optional<PatternTextures>, kPatterns> patterns_{};
    std::vector<std::tuple<std::shared_ptr<Material>, Pattern, Shelter>> patterned_;
    float unitsPerMeter_{1.0F};
    std::map<std::uint32_t, std::shared_ptr<Material>> cache_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, Glowing> glowing_;
    std::vector<std::shared_ptr<Material>> posters_;
    float glow_{1.0F};
};

// Meshes and surface materials shared by everything the game draws.
struct RenderAssets {
    std::unique_ptr<Mesh> cube;    // 1x1x1, base on y = 0
    std::unique_ptr<Mesh> plane;   // 1x1 on y = 0
    std::unique_ptr<Mesh> sphere;  // radius 1
    std::shared_ptr<Material> ground;
    std::shared_ptr<Material> street;
    std::shared_ptr<Material> habitat;
    std::shared_ptr<Material> workplace;
    std::shared_ptr<Material> tower;
    std::shared_ptr<Material> robot;
    std::shared_ptr<Material> highlight;
    // Roads and the land round the city: asphalt and concrete (patterns).
    std::shared_ptr<const Material> road;
    std::shared_ptr<const Material> land;
    // Colors of walls, furniture and robots.
    std::unique_ptr<MaterialPalette> palette;
    // Window panes with a room behind them; null when the shader or the room
    // atlas did not load, and panes are drawn as plain glass.
    std::unique_ptr<InteriorWindowLook> windows;
    // The walls of buildings far away; null when the tiles, the room atlas or a
    // shader did not load, and buildings keep their pieces at any distance.
    std::shared_ptr<FacadeLook> facades;
};

// Owns NEE's deferred pipeline and the game's render assets. Must be created
// and destroyed while the OpenGL context is current.
class GameRenderer {
public:
    // One labelled step of the renderer's GL work, the NEE demo's
    // BootGlStep: `label` feeds the boot screen's status line, `run` does
    // the work on the render thread. A step that throws is a required
    // failure like the demo's: the exception propagates to whoever runs
    // the steps.
    struct GlStep {
        const char* label;
        std::function<void()> run;
    };

    // Constructs empty - the constructor does no GL work, it only takes
    // what the steps read: the window's `width` and `height` for the
    // G-buffer, and `prepared`, what the boot decoded and imported on
    // NEE's loader workers (task AH): with it the steps upload their
    // textures from the decoded images and build their primitives from
    // their ModelData; nullptr - the lab, and the game until AH3 wires
    // the loader - the steps load every file synchronously, exactly as
    // today. `prepared` must outlive the steps' run. The caller runs
    // GlSteps() in order, right after construction, while the context is
    // current.
    GameRenderer(int width, int height, const BootAssets* prepared = nullptr);
    ~GameRenderer();
    GameRenderer(const GameRenderer&) = delete;
    GameRenderer& operator=(const GameRenderer&) = delete;
    // Movable so the boot can hand a finished renderer to the Game (AH6):
    // the move carries the GL handles across, and the moved-from stays
    // safe to destroy. Assignment stays deleted - only construction moves.
    GameRenderer(GameRenderer&&) = default;
    GameRenderer& operator=(GameRenderer&&) = delete;

    // The renderer's GL work as ordered steps: the shaders and the
    // pipelines, the texture uploads and the materials, the primitive
    // meshes. Run them all in order, right after construction; a step
    // that throws is a required failure and the exception propagates,
    // ending the boot as today's constructor throw does.
    [[nodiscard]] std::vector<GlStep> GlSteps();

    [[nodiscard]] RenderAssets& Assets() noexcept { return assets_; }
    // For a program without a boot, after the steps: reads the facade tiles of
    // simple buildings now. A file that does not load is logged.
    // REQ-294
    void LoadFacades();

    void Resize(int width, int height);
    // How the frame's HDR light maps to the screen.
    void SetToneMapping(const ToneMapping& toneMapping) {
        postProcess_->SetToneMapping(toneMapping);
    }
    [[nodiscard]] const ToneMapping& GetToneMapping() const {
        return postProcess_->GetToneMapping();
    }
    // How much light spills around bright surfaces.
    void SetBloom(const BloomSettings& bloom) {
        postProcess_->SetBloom(bloom);
    }
    [[nodiscard]] const BloomSettings& GetBloom() const {
        return postProcess_->GetBloom();
    }
    // The whole collection at once - reflections, shadows, bloom and tone
    // mapping - as the settings screen edits it; NEE applies it to
    // the three pipelines from the next frame.
    // REQ-265
    void SetRenderSettings(const RenderSettings& settings);
    // The sky behind everything; off (black) until set.
    void SetSky(const SkySettings& sky) { postProcess_->SetSky(sky); }
    void SetWetness(float wetness) const { assets_.palette->SetWetness(wetness); }
    // What the last frame drew and culled of the opaque geometry.
    [[nodiscard]] const RenderStatistics& GetStatistics() const {
        return deferredPipeline_->GetStatistics();
    }
    // Rain for a world of `unitsPerMeter`, with the particle shaders.
    [[nodiscard]] std::unique_ptr<RainEffect> MakeRain(float unitsPerMeter) const;
    // Draws the queued meshes lit by the scene's lights into the window's
    // framebuffer, which stays bound for UI drawn on top.
    void Render(const Scene& scene, const RenderQueue& queue,
                const Camera& camera);
    // Draws an outline round `crowds` and `meshes` over the picture Render has just made.
    // REQ-282
    void Outline(std::span<const InstanceGroupCommand> crowds, std::span<const MeshRenderCommand> meshes,
                 const Camera& camera);

private:
    friend struct BuildingTrial;  // REQ-285: tools/building_trial
    std::shared_ptr<Shader> meshShader_;
    std::shared_ptr<Shader> geometryShader_;
    std::shared_ptr<Shader> stencilShader_;
    std::shared_ptr<Shader> pointLightShader_;
    std::shared_ptr<Shader> spotLightShader_;
    std::shared_ptr<Shader> directionalLightShader_;
    std::shared_ptr<Shader> toneMapShader_;
    std::shared_ptr<Shader> bloomDownsampleShader_;
    std::shared_ptr<Shader> bloomUpsampleShader_;
    std::shared_ptr<Shader> skyShader_;
    std::shared_ptr<Shader> ssrMarchShader_;
    std::shared_ptr<Shader> ssrFoldShader_;
    std::shared_ptr<Shader> particleUpdateShader_;
    std::shared_ptr<Shader> particleShader_;
    std::shared_ptr<GBuffer> gBuffer_;
    std::shared_ptr<PostProcess> postProcess_;
    std::unique_ptr<ForwardPipeline> forwardPipeline_;
    std::unique_ptr<DeferredPipeline> deferredPipeline_;
    std::unique_ptr<SelectionOutline> outline_;
    RenderAssets assets_;
    // What the construction was told, for the GL steps to read: the
    // window's size for the G-buffer, and the boot's prepared store
    // (nullptr for the synchronous path). The constructor itself does no
    // GL work.
    int width_{0};
    int height_{0};
    const BootAssets* prepared_{nullptr};
};

}  // namespace mechapunk
