// REQ-285
// See Tiles.hpp.

#include "Tiles.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

#include "Shader.hpp"

namespace mechapunk::trial {
namespace {

constexpr float kPaneRoughness = 0.08F;

void Replace(std::string& text, const std::string& old, const std::string& next) {
    const auto at = text.find(old);
    if (at == std::string::npos) {
        throw std::runtime_error("InteriorWindow.fsh changed: no '" + old + "'");
    }
    text.replace(at, old.size(), next);
}

// Every look of every room.
template <typename Change>
void ForEachWindow(const RenderAssets& assets, Change change) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (unsigned look = 0; look < 32; ++look) {
            const auto material = assets.windows->Get(static_cast<WindowRoom>(room), (look & 1U) != 0, (look & 2U) != 0,
                                                      (look & 4U) != 0, (look & 8U) != 0, (look & 16U) != 0);
            change(const_cast<Material&>(*material));  // The trial's own renderer.
        }
    }
}

}  // namespace

bool IsPane(float metallic, float roughness) { return metallic > 0.98F && std::abs(roughness - kPaneRoughness) < 0.01F; }

WindowPictures::WindowPictures(RenderAssets& assets) : assets_(assets) {
    std::string source = ReadShaderSource("shaders/InteriorWindow.fsh");
    Replace(source, "fColor3 = vec4(0.0, roughness", "fColor3 = vec4(roughness < 0.1 ? 1.0 : 0.0, roughness");
    Replace(source, "Write(diffuse, emissive, 0.08)",
            "Write(diffuse, dot(emissiveColor, vec3(1.0)) > 0.0 ? LightColor(lamp, type) * (0.8 + 0.4 * Roll(lamp, 12u)) : vec3(0.0), 0.08)");
    Replace(source, "LightToLinear(emissive) * exposureScale", "emissive");
    auto shader = std::make_shared<Shader>();
    shader->AddShader(ReadShaderSource("shaders/InteriorWindow.vsh"), ShaderType::Vertex);
    shader->AddShader(source, ShaderType::Fragment);
    shader->Link();
    before_ = assets.windows->Get(WindowRoom::Home, false, false)->GetGeometryPassShader();
    ForEachWindow(assets, [&](Material& material) { material.SetGeometryPassShader(shader); });
}

WindowPictures::~WindowPictures() {
    ForEachWindow(assets_, [&](Material& material) { material.SetGeometryPassShader(before_); });
}

}  // namespace mechapunk::trial
