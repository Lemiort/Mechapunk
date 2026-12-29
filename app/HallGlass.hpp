#pragma once

// REQ-319
// Glass before a tall hall - City Hall's entrance, a mall's atrium, a cinema's
// foyer, a theater's lobby. Every pane of the hall carries the same box, so
// they all look into one space (assets/shaders/InteriorWindow.fsh), painted in
// assets/textures/halls.png (scripts/make_hall_atlas.py).

#include <cstddef>
#include <cstdint>

namespace mechapunk {

// The picture's rows, from the top, less None.
enum class HallPicture : std::uint8_t { None, CityHall, Mall, Cinema, Theater };
inline constexpr std::size_t kHallPictures = 4;
// Its columns: the hall's middle bay, and the bays beside it.
inline constexpr std::size_t kHallBays = 2;
inline constexpr std::size_t kHallFaceTexels = 256;
// How far in the second layer stands, as a share of the depth.
inline constexpr float kHallLayerDepth = 0.5F;

// The hall behind a pane, in metres on the building's lot: where its middle is
// along the pane, how high its floor is, its width and its height.
struct HallBox {
    HallPicture picture{HallPicture::None};
    float middle{};
    float foot{};
    float width{};
    float height{};
};

// The same as the pane sees it: how far the pane's middle stands from the
// hall's (toward +x or +z), and its lower edge over the hall's floor.
struct HallView {
    HallPicture picture{HallPicture::None};
    float across{};
    float up{};
    float width{};
    float height{};

    bool operator==(const HallView&) const = default;
};

// How deep the painted hall runs, and about how wide a bay of its picture is.
struct HallShape {
    float depth{};
    float bay{};
};
[[nodiscard]] constexpr HallShape ShapeOf(HallPicture picture) {
    switch (picture) {
        case HallPicture::CityHall: return {.depth = 14.0F, .bay = 8.0F};
        case HallPicture::Mall: return {.depth = 12.0F, .bay = 15.0F};
        case HallPicture::Cinema: return {.depth = 8.0F, .bay = 12.0F};
        case HallPicture::Theater: return {.depth = 8.0F, .bay = 12.0F};
        case HallPicture::None: break;
    }
    return {};
}
// How many bays a hall has: odd, so that one is the middle.
[[nodiscard]] constexpr int HallBaysOf(HallPicture picture, float width) {
    const float beside = ((width / ShapeOf(picture).bay) - 1.0F) * 0.5F;
    return beside < 0.5F ? 1 : (2 * static_cast<int>(beside + 0.5F)) + 1;
}

}  // namespace mechapunk
