// REQ-289
// See FacadeLook.hpp.

#include "FacadeLook.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include <spdlog/spdlog.h>

#include "InteriorWindows.hpp"

namespace mechapunk {
namespace {

constexpr int kChannels = 4;
constexpr float kAnisotropy = 8.0F;
// SimpleFacade.fsh's samplers: gSampler5 and on.
constexpr GLuint kRoomsUnit = Material::kFirstCustomTextureUnit;
constexpr GLuint kPicturesUnit = kRoomsUnit + 1;
constexpr GLuint kLightsUnit = kPicturesUnit + 3;
constexpr GLuint kDiceUnit = kLightsUnit + 1;

// One picture of all tiles, each a layer of an array texture. A tile of panes
// is twice as wide in the file: two texels of 8 bits a channel are one of 16.
GLuint LayersOf(const TileCatalogue& tiles, const DecodedImage& image, GLenum storage, bool panes) {
    const int width = panes ? image.width / 2 : image.width;
    const int bytes = panes ? kChannels * 2 : kChannels;
    const auto expected = static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * kChannels;
    const bool fits = std::ranges::all_of(tiles.tiles, [&](const Tile& tile) {
        return tile.x >= 0 && tile.y >= 0 && tile.x + kTileTexels <= width && tile.y + kTileTexels <= image.height;
    });
    if (tiles.tiles.empty() || image.pixels.size() != expected || !fits) {
        throw std::runtime_error("the facade tiles' pictures do not fit their catalogue");
    }
    const auto count = static_cast<GLsizei>(tiles.tiles.size());
    GLuint texture = 0;
    glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &texture);
    int levels = 1;
    for (int size = kTileTexels; size > 1 && !panes; size /= 2) {
        ++levels;
    }
    glTextureStorage3D(texture, levels, storage, kTileTexels, kTileTexels, count);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, width);
    for (GLsizei layer = 0; layer < count; ++layer) {
        const Tile& tile = tiles.tiles[static_cast<std::size_t>(layer)];
        const auto offset = ((static_cast<std::size_t>(tile.y) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(tile.x)) *
                            static_cast<std::size_t>(bytes);
        glTextureSubImage3D(texture, 0, 0, 0, layer, kTileTexels, kTileTexels, 1, panes ? GL_RGBA_INTEGER : GL_RGBA,
                            panes ? GL_UNSIGNED_SHORT : GL_UNSIGNED_BYTE, image.pixels.data() + offset);
    }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, panes ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, panes ? GL_NEAREST : GL_LINEAR);
    if (!panes) {
        glTextureParameterf(texture, GL_TEXTURE_MAX_ANISOTROPY, kAnisotropy);
        glGenerateTextureMipmap(texture);
    }
    return texture;
}

std::shared_ptr<Shader> WallShader() {
    // The rooms' own functions, so that every level draws the same rooms.
    const std::string rooms = ReadShaderSource("shaders/InteriorWindow.fsh");
    const auto begin = rooms.find("const vec3 kGlass");
    const auto end = rooms.find("void Write(");
    std::string source = ReadShaderSource("shaders/SimpleFacade.fsh");
    const std::string marker = "// InteriorWindow.fsh's functions";
    const auto at = source.find(marker);
    if (begin == std::string::npos || end == std::string::npos || at == std::string::npos) {
        throw std::runtime_error("the window shaders do not belong together");
    }
    source.replace(at, marker.size(), rooms.substr(begin, end - begin));
    auto shader = std::make_shared<Shader>();
    shader->AddShader(ReadShaderSource("shaders/SimpleFacade.vsh"), ShaderType::Vertex);
    shader->AddShader(source, ShaderType::Fragment);
    shader->Link();
    return shader;
}

}  // namespace

FacadeLook::FacadeLook(std::shared_ptr<Shader> surface, const FacadeFiles& files, const std::shared_ptr<Texture2D>& rooms)
    : rooms_(rooms) {
    if (!files.Whole()) {
        throw std::runtime_error("facade tiles are missing");
    }
    tiles_ = *files.catalogue;
    const auto shader = WallShader();
    try {
        pictures_[0] = LayersOf(tiles_, *files.base, GL_SRGB8_ALPHA8, false);
        pictures_[1] = LayersOf(tiles_, *files.surface, GL_RGBA8, false);
        pictures_[2] = LayersOf(tiles_, *files.panes, GL_RGBA16UI, true);
    } catch (...) {
        glDeleteTextures(static_cast<GLsizei>(pictures_.size()), pictures_.data());
        throw;
    }
    walls_ = std::make_shared<Material>(gsl_lite::not_null{std::move(surface)});
    walls_->SetGeometryPassShader(shader);
    walls_->SetTexture(rooms_, kRoomsUnit);
    walls_->SetVector("atlas", {static_cast<float>(kRoomVariants), static_cast<float>(kWindowRooms),
                                static_cast<float>(kFaceTexels), kFurnitureDepth});
    for (std::size_t index = 0; index < kPictures; ++index) {
        walls_->SetTexture(pictures_.at(index), kPicturesUnit + static_cast<GLuint>(index));
    }
    walls_->SetTexture(windows_.Lights(), kLightsUnit);
    walls_->SetTexture(windows_.Dice(), kDiceUnit);
    Compare(false);
    SetGlow(1.0F);
}

FacadeLook::~FacadeLook() { glDeleteTextures(static_cast<GLsizei>(pictures_.size()), pictures_.data()); }

std::uint32_t FacadeLook::AddWindows(std::span<const WindowCell> cells) {
    const std::uint32_t first = windows_.Add(cells);
    // The map may have grown into new textures.
    walls_->SetTexture(windows_.Lights(), kLightsUnit);
    walls_->SetTexture(windows_.Dice(), kDiceUnit);
    return first;
}

void FacadeLook::SetGlow(float glow) { walls_->SetEmissiveColor(glm::vec3{glow}); }

void FacadeLook::Missing(const Facades& facades) {
    for (const FacadeWall& wall : facades.walls) {
        if (!NeedsTile(wall.kind) || tiles_.Find(wall.kind)) {
            continue;
        }
        if (const std::string name = NameOf(TileKindOf(wall.kind)); missing_.insert(name).second) {
            spdlog::warn("no facade tile for {}: its buildings keep their pieces at any distance", name);
        }
    }
}

}  // namespace mechapunk
