#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>

#include "Camera.hpp"
#include "DebugRenderer.hpp"
#include "DeferredPipeline.hpp"
#include "Finish.hpp"
#include "ForwardPipeline.hpp"
#include "GBuffer.hpp"
#include "InteriorWindowLook.hpp"
#include "Material.hpp"
#include "Mesh.hpp"
#include "PhotometricUnits.hpp"
#include "PostProcess.hpp"
#include "Rain.hpp"
#include "RenderQueue.hpp"
#include "Scene.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "mechapunk/sim/City.hpp"

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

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

// Solid-color surfaces, made on first use and shared by color and finish.
class MaterialPalette {
public:
    MaterialPalette(std::shared_ptr<Shader> shader,
                    std::shared_ptr<Texture2D> white,
                    std::shared_ptr<Texture2D> flatNormal);
    [[nodiscard]] std::shared_ptr<const Material> Get(glm::vec3 color,
                                                      Finish finish = Finish::Matte);
    // A surface of `color` that also gives off light of `emissive`, such as
    // a neon tube, a screen or a lit window. Every glowing surface is scaled
    // by the glow set with SetGlow.
    [[nodiscard]] std::shared_ptr<const Material> GetGlowing(glm::vec3 color,
                                                             glm::vec3 emissive,
                                                             Finish finish = Finish::Gloss);
    // How strongly glowing surfaces shine, 1 at night.
    void SetGlow(float glow);

private:
    struct Glowing {
        std::shared_ptr<Material> material;
        glm::vec3 emissive;
    };
    [[nodiscard]] std::shared_ptr<Material> Make(glm::vec3 color, Finish finish) const;

    std::shared_ptr<Shader> shader_;
    std::shared_ptr<Texture2D> white_;
    std::shared_ptr<Texture2D> flatNormal_;
    std::map<std::uint32_t, std::shared_ptr<Material>> cache_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, Glowing> glowing_;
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
    // Colors of walls, furniture and robots.
    std::unique_ptr<MaterialPalette> palette;
    // Window panes with a room behind them; null when the shader or the room
    // atlas did not load, and panes are drawn as plain glass.
    std::unique_ptr<InteriorWindowLook> windows;
};

// Owns NEE's deferred pipeline and the game's render assets. Must be created
// and destroyed while the OpenGL context is current.
class GameRenderer {
public:
    GameRenderer(int width, int height);
    ~GameRenderer();
    GameRenderer(const GameRenderer&) = delete;
    GameRenderer& operator=(const GameRenderer&) = delete;
    GameRenderer(GameRenderer&&) = delete;
    GameRenderer& operator=(GameRenderer&&) = delete;

    [[nodiscard]] RenderAssets& Assets() noexcept { return assets_; }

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
    // The sky behind everything; off (black) until set.
    void SetSky(const SkySettings& sky) { postProcess_->SetSky(sky); }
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

private:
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
    std::shared_ptr<Shader> particleUpdateShader_;
    std::shared_ptr<Shader> particleShader_;
    std::shared_ptr<GBuffer> gBuffer_;
    std::shared_ptr<PostProcess> postProcess_;
    std::unique_ptr<ForwardPipeline> forwardPipeline_;
    std::unique_ptr<DeferredPipeline> deferredPipeline_;
    RenderAssets assets_;
};

}  // namespace mechapunk
