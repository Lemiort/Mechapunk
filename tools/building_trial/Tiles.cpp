// REQ-285
// See Tiles.hpp.

#include "Tiles.hpp"

#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "Shader.hpp"
#include "Texture.hpp"

namespace mechapunk::trial {
namespace {

constexpr float kPaneRoughness = 0.08F;

void Replace(std::string& text, const std::string& old, const std::string& next) {
    const auto at = text.find(old);
    if (at == std::string::npos) {
        throw std::runtime_error("InteriorWindow.fsh changed: no '" + old + "'");
    }
    text.replace(at, old.size(), next);
}

// Every look of every room.
template <typename Change>
void ForEachWindow(const RenderAssets& assets, Change change) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (unsigned look = 0; look < 32; ++look) {
            const auto material = assets.windows->Get(static_cast<WindowRoom>(room), (look & 1U) != 0, (look & 2U) != 0,
                                                      (look & 4U) != 0, (look & 8U) != 0, (look & 16U) != 0);
            change(const_cast<Material&>(*material));  // The trial's own renderer.
        }
    }
}

}  // namespace

Tiles LoadTiles() {
    const std::string folder = "textures/facades/";
    auto catalogue = ReadTileCatalogue(folder + "facades.json");
    if (!catalogue) {
        throw std::runtime_error(catalogue.error());
    }
    Tiles tiles{.catalogue = std::move(*catalogue)};
    const auto count = static_cast<GLsizei>(tiles.catalogue.tiles.size());
    struct Picture {
        const char* file;
        ColorSpace space;
        GLenum storage;
        GLenum format;
        GLenum type;
    };
    // Panes: two texels of 8 bits a channel in the file are one of 16 here.
    const std::array<Picture, kTilePictures> kPictures{{
        {.file = "facades_base.png", .space = ColorSpace::Srgb, .storage = GL_SRGB8_ALPHA8, .format = GL_RGBA, .type = GL_UNSIGNED_BYTE},
        {.file = "facades_surface.png", .space = ColorSpace::Linear, .storage = GL_RGBA8, .format = GL_RGBA, .type = GL_UNSIGNED_BYTE},
        {.file = "facades_panes.png", .space = ColorSpace::Linear, .storage = GL_RGBA16UI, .format = GL_RGBA_INTEGER, .type = GL_UNSIGNED_SHORT},
    }};
    for (std::size_t index = 0; index < kTilePictures; ++index) {
        const Picture& picture = kPictures.at(index);
        const bool panes = index == TilePane;
        const auto image = DecodeImage(folder + picture.file, picture.space);
        if (!image) {
            throw std::runtime_error(std::format("cannot read {}", picture.file));
        }
        GLuint& texture = tiles.pictures.at(index);
        glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &texture);
        glTextureStorage3D(texture, panes ? 1 : 9, picture.storage, kTileTexels, kTileTexels, count);
        const int bytes = panes ? 8 : 4;
        const int width = panes ? image->width / 2 : image->width;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, width);
        for (GLsizei layer = 0; layer < count; ++layer) {
            const Tile& tile = tiles.catalogue.tiles[static_cast<std::size_t>(layer)];
            const auto offset = static_cast<std::size_t>(((tile.y * width) + tile.x) * bytes);
            glTextureSubImage3D(texture, 0, 0, 0, layer, kTileTexels, kTileTexels, 1, picture.format, picture.type, image->pixels.data() + offset);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, panes ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, panes ? GL_NEAREST : GL_LINEAR);
        if (!panes) {
            glTextureParameterf(texture, GL_TEXTURE_MAX_ANISOTROPY, 8.0F);
            glGenerateTextureMipmap(texture);
        }
    }
    return tiles;
}

bool IsPane(float metallic, float roughness) { return metallic > 0.98F && std::abs(roughness - kPaneRoughness) < 0.01F; }

WindowPictures::WindowPictures(RenderAssets& assets, WindowPicture picture) : assets_(assets) {
    std::string source = ReadShaderSource("shaders/InteriorWindow.fsh");
    // Panes stand on whole centimetres, where the processor and the graphics
    // card may round to different sides: kNudge moves the steps off them.
    const std::string nudge = std::format(" + {:.4f}", kNudge);
    Replace(source, "floor(paneCenter * 3.0 / meter)", "floor(paneCenter * 3.0 / meter" + nudge + ")");
    Replace(source, "floor(paneCenter.y * 2.0 / meter)", "floor(paneCenter.y * 2.0 / meter" + nudge + ")");
    Replace(source, "floor(dot(paneCenter, outAxis) * 2.0 / meter)", "floor(dot(paneCenter, outAxis) * 2.0 / meter" + nudge + ")");
    if (picture != WindowPicture::Game) {
        Replace(source, "fColor3 = vec4(0.0, roughness", "fColor3 = vec4(roughness < 0.1 ? 1.0 : 0.0, roughness");
    }
    if (picture == WindowPicture::Light) {
        Replace(source, "Write(diffuse, emissive, 0.08)",
                "Write(diffuse, dot(emissiveColor, vec3(1.0)) > 0.0 ? LightColor(lamp, type) * (0.8 + 0.4 * Roll(lamp, 12u)) : vec3(0.0), 0.08)");
        Replace(source, "LightToLinear(emissive) * exposureScale", "emissive");
    }
    auto shader = std::make_shared<Shader>();
    shader->AddShader(ReadShaderSource("shaders/InteriorWindow.vsh"), ShaderType::Vertex);
    shader->AddShader(source, ShaderType::Fragment);
    shader->Link();
    before_ = assets.windows->Get(WindowRoom::Home, false, false)->GetGeometryPassShader();
    ForEachWindow(assets, [&](Material& material) { material.SetGeometryPassShader(shader); });
}

WindowPictures::~WindowPictures() {
    ForEachWindow(assets_, [&](Material& material) { material.SetGeometryPassShader(before_); });
}

}  // namespace mechapunk::trial
