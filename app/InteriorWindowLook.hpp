#pragma once

// The materials of interior-mapped window panes (InteriorWindows.hpp): one per
// room type, lit or dark, each drawn by the deferred geometry pass with
// shaders/InteriorWindow.vsh and .fsh (NEE's Material::SetGeometryPassShader)
// and reading the room atlas, textures/interiors.png. Must be created and
// destroyed while the OpenGL context is current.

#include <array>
#include <map>
#include <memory>
#include <tuple>

#include "InteriorWindows.hpp"
#include "KitLook.hpp"
#include "Material.hpp"
#include "Shader.hpp"
#include "Texture.hpp"

namespace mechapunk {

class InteriorWindowLook {
public:
    // `surface` is the shader the materials name for the forward pipeline
    // (the palette's), `window` the interior-mapping geometry shader. Without
    // `halls`, tall halls (HallGlass.hpp) are drawn as rooms.
    InteriorWindowLook(std::shared_ptr<Shader> surface, std::shared_ptr<Shader> window,
                       std::shared_ptr<Texture2D> atlas, std::shared_ptr<Texture2D> flatNormal,
                       std::shared_ptr<Texture2D> halls);
    // The material of a window pane on a floor of `room`, or before a tall hall.
    [[nodiscard]] std::shared_ptr<const Material> Of(const KitDraw& pane, WindowRoom room);
    // A pane looking into a room of `room`, its light on or off; panorama
    // glass looks into a hall, which ends in the glazing of the next wall at
    // an outside corner (its low end, toward -x or -z of the pane, or high);
    // panorama glass faces out toward -x or -z when `facesLow`.
    [[nodiscard]] std::shared_ptr<const Material> Get(WindowRoom room, bool lit, bool panorama,
                                                      bool cornerLow = false, bool cornerHigh = false,
                                                      bool facesLow = false) const;
    // How many world units make a meter: the rooms' sizes follow it.
    void SetUnitsPerMeter(float unitsPerMeter);
    // How strongly lit rooms shine, as MaterialPalette::SetGlow.
    void SetGlow(float glow);
    // The rooms' pictures, for simple buildings (REQ-285).
    [[nodiscard]] const std::shared_ptr<Texture2D>& Atlas() const { return atlas_; }

private:
    // A hall as a pane sees it, in centimetres: picture, across, up, width,
    // height, lit, facing low.
    using HallKey = std::tuple<HallPicture, int, int, int, int, bool, bool>;
    void SizeHall(Material& material, const HallKey& key) const;

    std::shared_ptr<Shader> surface_;
    std::shared_ptr<Texture2D> flatNormal_;
    std::shared_ptr<Texture2D> halls_;
    std::map<HallKey, std::shared_ptr<Material>> hallMaterials_;
    float unitsPerMeter_{1.0F};
    float glow_{1.0F};
    std::shared_ptr<Shader> window_;
    std::shared_ptr<Texture2D> atlas_;  // Materials borrow its handle.
    // Per room type, by look: lit (1), panorama (2), corner low (4), corner
    // high (8) and facing low (16) added up.
    static constexpr std::size_t kLooks = 32;
    std::array<std::array<std::shared_ptr<Material>, kLooks>, kWindowRooms> materials_;
};

}  // namespace mechapunk
