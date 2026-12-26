#pragma once

// REQ-285
// The shipped facade tiles as textures (FacadeTiles.hpp), one layer of an array
// texture each, and the window shader changed so that windows can be compared.

#include <glad/gl.h>

#include <array>
#include <cstdint>
#include <memory>

#include "Buildings.hpp"
#include "FacadeTiles.hpp"

namespace mechapunk::trial {

// Which of the tiles' pictures.
enum TilePicture : std::uint8_t {
    TileColor,    // sRGB
    TileSurface,  // the normal's right and up, metallic, roughness
    TilePane,     // 0 on the wall, else what SimpleFacade.fsh reads, 16 bits each
    kTilePictures
};

struct Tiles {
    TileCatalogue catalogue;
    std::array<GLuint, kTilePictures> pictures{};
};

// From textures/facades. Throws when they cannot be read.
[[nodiscard]] Tiles LoadTiles();

// Added to a pane's place, in steps of the windows' dice.
inline constexpr float kNudge = 0.0137F;

// The interior window shader changed for a purpose: what it writes as light.
enum class WindowPicture : std::uint8_t {
    Game,   // as the game draws it, but for kNudge
    Light,  // the light's colour alone, to compare windows
};
// Draws the game's window panes with a changed shader until destroyed.
class WindowPictures {
public:
    WindowPictures(RenderAssets& assets, WindowPicture picture);
    ~WindowPictures();
    WindowPictures(const WindowPictures&) = delete;
    WindowPictures& operator=(const WindowPictures&) = delete;

private:
    RenderAssets& assets_;
    std::shared_ptr<Shader> before_;
};

// Whether the G-buffer's metallic and roughness are those of a pane drawn by
// WindowPictures.
[[nodiscard]] bool IsPane(float metallic, float roughness);

}  // namespace mechapunk::trial
