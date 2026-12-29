// The materials of interior-mapped window panes. See InteriorWindowLook.hpp.

#include "InteriorWindowLook.hpp"

#include <cmath>
#include <glm/ext/vector_float4.hpp>
#include <utility>

namespace mechapunk {
namespace {

// The atlas's texture unit, the first custom one (Material::SetTexture);
// the shader reads it as gSampler5.
constexpr unsigned kAtlasUnit = Material::kFirstCustomTextureUnit;

bool Lit(std::size_t look) { return (look & 1U) != 0; }
bool Hall(std::size_t look) { return (look & 2U) != 0; }
bool CornerLow(std::size_t look) { return (look & 4U) != 0; }
bool CornerHigh(std::size_t look) { return (look & 8U) != 0; }
bool FacesLow(std::size_t look) { return (look & 16U) != 0; }

}  // namespace

InteriorWindowLook::InteriorWindowLook(std::shared_ptr<Shader> surface, std::shared_ptr<Shader> window,
                                       std::shared_ptr<Texture2D> atlas,
                                       std::shared_ptr<Texture2D> flatNormal, std::shared_ptr<Texture2D> halls)
    : surface_(std::move(surface)), flatNormal_(std::move(flatNormal)), halls_(std::move(halls)),
      window_(std::move(window)), atlas_(std::move(atlas)) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (std::size_t look = 0; look < kLooks; ++look) {
            auto material = std::make_shared<Material>(gsl_lite::not_null{surface_});
            material->SetNormalTexture(flatNormal_);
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

std::shared_ptr<const Material> InteriorWindowLook::Of(const KitDraw& pane, WindowRoom room) {
    const bool lit = pane.glow != glm::vec3(0.0F);
    if (pane.hall.picture == HallPicture::None || halls_ == nullptr) {
        return Get(room, lit, pane.panorama, pane.cornerLow, pane.cornerHigh, pane.outward < 0);
    }
    const auto centimetres = [](float meters) { return static_cast<int>(std::lround(meters * 100.0F)); };
    const HallKey key{pane.hall.picture,           centimetres(pane.hall.across), centimetres(pane.hall.up),
                      centimetres(pane.hall.width), centimetres(pane.hall.height), lit, pane.outward < 0};
    std::shared_ptr<Material>& material = hallMaterials_[key];
    if (material == nullptr) {
        material = std::make_shared<Material>(gsl_lite::not_null{surface_});
        material->SetNormalTexture(flatNormal_);
        material->SetTexture(halls_, kAtlasUnit);
        material->SetGeometryPassShader(window_);
        material->SetVector("atlas", glm::vec4{static_cast<float>(kHallBays), static_cast<float>(kHallPictures),
                                               static_cast<float>(kHallFaceTexels), kHallLayerDepth});
        material->SetVector("outward", glm::vec4{pane.outward < 0 ? -1.0F : 1.0F, 0.0F, 0.0F, 0.0F});
        material->SetEmissiveColor(lit ? kKitWindowLight * glow_ : glm::vec3(0.0F));
        SizeHall(*material, key);
    }
    return material;
}

void InteriorWindowLook::SizeHall(Material& material, const HallKey& key) const {
    const auto& [picture, across, up, width, height, lit, low] = key;
    const auto units = [this](int centimetres) { return static_cast<float>(centimetres) * 0.01F * unitsPerMeter_; };
    const int bays = HallBaysOf(picture, static_cast<float>(width) * 0.01F);
    material.SetVector("room", glm::vec4{static_cast<float>(picture) - 1.0F, ShapeOf(picture).depth * unitsPerMeter_,
                                         units(width) / static_cast<float>(bays), 0.0F});
    material.SetVector("pane", glm::vec4{0.0F, unitsPerMeter_, 0.0F, 0.0F});
    material.SetVector("hall", glm::vec4{units(across), units(up), units(width), units(height)});
}

void InteriorWindowLook::SetUnitsPerMeter(float unitsPerMeter) {
    unitsPerMeter_ = unitsPerMeter;
    for (const auto& [key, material] : hallMaterials_) {
        SizeHall(*material, key);
    }
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (std::size_t look = 0; look < kLooks; ++look) {
            const auto& material = materials_.at(room).at(look);
            material->SetVector("room", glm::vec4{static_cast<float>(room), kRoomDepthMeters * unitsPerMeter,
                                                  kRoomWidthMeters * unitsPerMeter, kSillMeters * unitsPerMeter});
            material->SetVector("pane", glm::vec4{Hall(look) ? 1.0F : 0.0F, unitsPerMeter, CornerLow(look) ? 1.0F : 0.0F,
                                                  CornerHigh(look) ? 1.0F : 0.0F});
            material->SetVector("outward", glm::vec4{FacesLow(look) ? -1.0F : 1.0F, 0.0F, 0.0F, 0.0F});
            material->SetVector("hall", glm::vec4{0.0F});
        }
    }
}

void InteriorWindowLook::SetGlow(float glow) {
    glow_ = glow;
    for (const auto& [key, material] : hallMaterials_) {
        material->SetEmissiveColor(std::get<5>(key) ? kKitWindowLight * glow : glm::vec3(0.0F));
    }
    for (const auto& looks : materials_) {
        for (std::size_t look = 0; look < kLooks; ++look) {
            if (Lit(look)) {
                looks.at(look)->SetEmissiveColor(kKitWindowLight * glow);
            }
        }
    }
}

}  // namespace mechapunk
