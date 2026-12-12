// The materials of interior-mapped window panes. See InteriorWindowLook.hpp.

#include "InteriorWindowLook.hpp"

#include <glm/ext/vector_float4.hpp>
#include <utility>

#include "KitLook.hpp"

namespace mechapunk {
namespace {

// The atlas's texture unit: custom units run from 4 (Material::SetTexture).
constexpr unsigned kAtlasUnit = 4;

bool Lit(std::size_t look) { return look % 2 == 1; }
bool Hall(std::size_t look) { return look >= 2; }

}  // namespace

InteriorWindowLook::InteriorWindowLook(std::shared_ptr<Shader> surface, std::shared_ptr<Shader> window,
                                       std::shared_ptr<Texture2D> atlas,
                                       std::shared_ptr<Texture2D> flatNormal,
                                       std::shared_ptr<Texture2D> specular)
    : window_(std::move(window)), atlas_(std::move(atlas)) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (std::size_t look = 0; look < 4; ++look) {
            auto material = std::make_shared<Material>(gsl_lite::not_null{surface});
            material->SetNormalTexture(flatNormal);
            material->SetSpecularTexture(specular);
            material->SetTexture(atlas_, kAtlasUnit);
            material->SetGeometryPassShader(window_);
            material->SetVector("atlas", glm::vec4{static_cast<float>(kRoomVariants),
                                                   static_cast<float>(kWindowRooms),
                                                   static_cast<float>(kFaceTexels), kFurnitureDepth});
            material->SetEmissiveColor(Lit(look) ? kKitWindowLight : glm::vec3(0.0F));
            materials_.at(room).at(look) = std::move(material);
        }
    }
    SetUnitsPerMeter(1.0F);
}

std::shared_ptr<const Material> InteriorWindowLook::Get(WindowRoom room, bool lit, bool panorama) const {
    return materials_.at(static_cast<std::size_t>(room)).at((panorama ? 2 : 0) + (lit ? 1 : 0));
}

void InteriorWindowLook::SetUnitsPerMeter(float unitsPerMeter) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (std::size_t look = 0; look < 4; ++look) {
            const auto& material = materials_.at(room).at(look);
            material->SetVector("room", glm::vec4{static_cast<float>(room), kRoomDepthMeters * unitsPerMeter,
                                                  kRoomWidthMeters * unitsPerMeter, kSillMeters * unitsPerMeter});
            material->SetVector("pane", glm::vec4{Hall(look) ? 1.0F : 0.0F, unitsPerMeter, 0.0F, 0.0F});
        }
    }
}

void InteriorWindowLook::SetGlow(float glow) {
    for (const auto& looks : materials_) {
        for (std::size_t look = 0; look < 4; ++look) {
            if (Lit(look)) {
                looks.at(look)->SetEmissiveColor(kKitWindowLight * glow);
            }
        }
    }
}

}  // namespace mechapunk
