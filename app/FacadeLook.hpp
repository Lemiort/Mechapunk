#pragma once

// REQ-289
// The material of simple buildings' walls: the facade tiles
// (FacadeTiles.hpp), the rooms' pictures and the map of all their windows,
// drawn by shaders/SimpleFacade.vsh and .fsh. One for the whole game. Must be
// created and destroyed while the OpenGL context is current.

#include <glad/gl.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>

#include <glm/ext/vector_float4.hpp>

#include "FacadeTiles.hpp"
#include "Material.hpp"
#include "Shader.hpp"
#include "Texture.hpp"
#include "WindowMap.hpp"

namespace mechapunk {

// What the loading screen reads from textures/facades.
struct FacadeFiles {
    std::optional<TileCatalogue> catalogue;
    std::optional<DecodedImage> base;     // sRGB
    std::optional<DecodedImage> surface;  // the normal's right and up, metallic, roughness
    std::optional<DecodedImage> panes;    // two texels: four numbers of 16 bits
    [[nodiscard]] bool Whole() const { return catalogue && base && surface && panes; }
};

class FacadeLook {
public:
    // `surface` is the shader the material names for the forward pipeline.
    // Throws when the files do not belong together or a shader fails.
    FacadeLook(std::shared_ptr<Shader> surface, const FacadeFiles& files, const std::shared_ptr<Texture2D>& rooms);
    ~FacadeLook();
    FacadeLook(const FacadeLook&) = delete;
    FacadeLook& operator=(const FacadeLook&) = delete;

    [[nodiscard]] const TileCatalogue& Tiles() const { return tiles_; }
    [[nodiscard]] const std::shared_ptr<Material>& Walls() const { return walls_; }
    // Puts a building's windows on the map and says where they start.
    [[nodiscard]] std::uint32_t AddWindows(std::span<const WindowCell> cells);
    void RemoveWindows(std::uint32_t first, std::uint32_t count) { windows_.Remove(first, count); }
    // How strongly lit rooms shine, as InteriorWindowLook::SetGlow.
    void SetGlow(float glow);
    // Writes the panes' light alone, for the building trial's comparison.
    void Compare(bool on) { walls_->SetVector("compare", glm::vec4(on ? 1.0F : 0.0F)); }
    // Logs, once for each kind, which of the walls have no tile (research.md R11).
    void Missing(const Facades& facades);

private:
    static constexpr std::size_t kPictures = 3;
    TileCatalogue tiles_;
    WindowMap windows_;
    std::array<GLuint, kPictures> pictures_{};
    std::shared_ptr<Texture2D> rooms_;  // The material borrows its handle.
    std::shared_ptr<Material> walls_;
    std::set<std::string> missing_;
};

}  // namespace mechapunk
