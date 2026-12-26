#pragma once

// REQ-287
// Photographs a stretch of a real wall for its facade tile, through the game's
// own renderer (specs/005-building-lod/contracts/facade-tiles.md).

#include <cstdint>
#include <memory>
#include <vector>

#include "../building_trial/Buildings.hpp"
#include "FacadeExamples.hpp"

namespace mechapunk::bake {

// Rows from the bottom, kTileTexels squared.
struct TilePictures {
    std::vector<std::uint8_t> base;     // 3 bytes: the wall's colour, sRGB
    std::vector<std::uint8_t> surface;  // 4: the normal's right and up, metallic, roughness
    std::vector<std::uint8_t> panes;    // 8: four numbers of 16 bits
    float glassShare{};
};

// Draws window panes, while it lives, so that the camera can tell them from
// their edges and everything else.
class MarkedPanes {
public:
    explicit MarkedPanes(RenderAssets& assets);
    ~MarkedPanes();
    MarkedPanes(const MarkedPanes&) = delete;
    MarkedPanes& operator=(const MarkedPanes&) = delete;

private:
    void Use(const std::shared_ptr<Shader>& shader);
    RenderAssets& assets_;
    std::shared_ptr<Shader> before_;
};

// Changes the renderer's size.
[[nodiscard]] TilePictures Photograph(GameRenderer& renderer, CityView& view, const TileExample& example);

}  // namespace mechapunk::bake
