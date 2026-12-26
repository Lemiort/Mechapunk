#pragma once

// REQ-285
// The facade tiles of the trial: a photograph of up to 4 by 4 window cells of
// a real wall for each kind of wall, one layer of an array texture each
// (specs/005-building-lod/contracts/facade-tiles.md), made without the light
// of the rooms, which the window map brings (Simple.hpp).

#include <glad/gl.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "Buildings.hpp"

namespace mechapunk::trial {

inline constexpr int kTileCells = 4;
inline constexpr int kCellTexels = 64;
inline constexpr int kTileTexels = kTileCells * kCellTexels;

// Which of the tile's pictures.
enum TilePicture : std::uint8_t {
    TileColor,    // sRGB; the panes with their rooms by daylight
    TileSurface,  // the normal's right and up, metallic, roughness
    TileRoom,     // sRGB, times .a: the lit room in white light; .a the share of glass
    TilePane,     // 0 on the wall, else the pane's number in its cell plus one
    kTilePictures
};

struct Tiles {
    std::map<FacadeKind, int> layers;
    std::array<GLuint, kTilePictures> pictures{};
    double seconds{};
};

// Added to a pane's place, in steps of the windows' dice.
inline constexpr float kNudge = 0.0137F;

// The interior window shader changed for a purpose: what it writes as light.
enum class WindowPicture : std::uint8_t {
    Game,   // as the game draws it, but for kNudge
    Room,   // the room without any light's colour, for the tiles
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

// Changes the renderer's size. Writes the tiles' colours as raw RGBA to `out`.
[[nodiscard]] Tiles BakeTiles(GameRenderer& renderer, CityView& view, const std::vector<const TrialBuilding*>& buildings,
                              const std::filesystem::path& out);

[[nodiscard]] std::string NameOf(const FacadeKind& kind);

// A mast, a tank's legs: a frame that stands on a roof, seen against the sky.
[[nodiscard]] bool StandsOnRoof(const TrialBuilding& building, const KitPiece& piece);

// Pieces that are drawn as boxes of the simple form and so not in the tiles.
[[nodiscard]] bool IsBoxOfSimple(const TrialBuilding& building, const KitPiece& piece);

}  // namespace mechapunk::trial
