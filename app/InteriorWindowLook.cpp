// The materials of interior-mapped window panes. See InteriorWindowLook.hpp.

#include "InteriorWindowLook.hpp"

#include <glm/ext/vector_float4.hpp>
#include <utility>

#include "KitLook.hpp"

namespace mechapunk {
namespace {

// The atlas's texture unit: custom units run from 4 (Material::SetTexture).
constexpr unsigned kAtlasUnit = 4;

bool Lit(std::size_t look) { return (look & 1U) != 0; }
bool Hall(std::size_t look) { return (look & 2U) != 0; }
bool CornerLow(std::size_t look) { return (look & 4U) != 0; }
bool CornerHigh(std::size_t look) { return (look & 8U) != 0; }
bool FacesLow(std::size_t look) { return (look & 16U) != 0; }

}  // namespace

InteriorWindowLook::InteriorWindowLook(std::shared_ptr<Shader> surface, std::shared_ptr<Shader> window,
                                       std::shared_ptr<Texture2D> atlas,
                                       std::shared_ptr<Texture2D> flatNormal,
                                       std::shared_ptr<Texture2D> specular)
    : window_(std::move(window)), atlas_(std::move(atlas)) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (std::size_t look = 0; look < kLooks; ++look) {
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

std::shared_ptr<const Material> InteriorWindowLook::Get(WindowRoom room, bool lit, bool panorama, bool cornerLow,
                                                        bool cornerHigh, bool facesLow) const {
    // Only a hall ends at a corner: a room has its own side walls. Only
    // panorama glass reads which way it faces (clear from inside).
    const std::size_t look = (lit ? 1U : 0U) + (panorama ? 2U : 0U) + (panorama && cornerLow ? 4U : 0U) +
                             (panorama && cornerHigh ? 8U : 0U) + (panorama && facesLow ? 16U : 0U);
    return materials_.at(static_cast<std::size_t>(room)).at(look);
}

void InteriorWindowLook::SetUnitsPerMeter(float unitsPerMeter) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (std::size_t look = 0; look < kLooks; ++look) {
            const auto& material = materials_.at(room).at(look);
            material->SetVector("room", glm::vec4{static_cast<float>(room), kRoomDepthMeters * unitsPerMeter,
                                                  kRoomWidthMeters * unitsPerMeter, kSillMeters * unitsPerMeter});
            material->SetVector("pane", glm::vec4{Hall(look) ? 1.0F : 0.0F, unitsPerMeter, CornerLow(look) ? 1.0F : 0.0F,
                                                  CornerHigh(look) ? 1.0F : 0.0F});
            material->SetVector("outward", glm::vec4{FacesLow(look) ? -1.0F : 1.0F, 0.0F, 0.0F, 0.0F});
        }
    }
}

void InteriorWindowLook::SetGlow(float glow) {
    for (const auto& looks : materials_) {
        for (std::size_t look = 0; look < kLooks; ++look) {
            if (Lit(look)) {
                looks.at(look)->SetEmissiveColor(kKitWindowLight * glow);
            }
        }
    }
}

}  // namespace mechapunk
