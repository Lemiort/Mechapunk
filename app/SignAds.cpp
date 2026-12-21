#include "SignAds.hpp"

#include <array>

#include <glm/common.hpp>

#include "mechapunk/sim/architect/KitFloorplate.hpp"

namespace mechapunk {
namespace {

// The file of each poster, in index order: four artworks of the Ozon671
// universe (scripts/make_ad_textures.py) in four shapes, the shape first in
// each group of four.
// REQ-214
constexpr std::array<const char*, kSignAds> kSignAdFiles{
    "brepsi_blade.png",      "brepsi_panel.png",     "brepsi_board.png",     "brepsi_band.png",
    "brepsi_merch_blade.png", "brepsi_merch_panel.png", "brepsi_merch_board.png", "brepsi_merch_band.png",
    "kolhoz_blade.png",      "kolhoz_panel.png",     "kolhoz_board.png",     "kolhoz_band.png",
    "tikhii_den_blade.png",  "tikhii_den_panel.png", "tikhii_den_board.png", "tikhii_den_band.png",
};

}  // namespace

// REQ-215
int SignAd(std::uint64_t seed, std::uint32_t n, glm::vec3 a, glm::vec3 b) {
    // The shape from the piece's face - its widest horizontal side over its
    // height: a blade is tall and narrow, a band a strip.
    const glm::vec3 size = glm::max(a, b) - glm::min(a, b);
    const float ratio = size.y > 1e-3F ? glm::max(size.x, size.z) / size.y : 4.0F;
    const int shape = ratio < 0.6F ? 0 : ratio < 1.6F ? 1 : ratio < 4.5F ? 2 : 3;
    // The artwork from the lab's hash of the building's seed and the sign's
    // number, so the same building always wears the same ads.
    return static_cast<int>(kit::Hash(seed, n) % 4U) * 4 + shape;
}

const char* SignAdName(int index) {
    return kSignAdFiles.at(static_cast<std::size_t>(index));
}

}  // namespace mechapunk
