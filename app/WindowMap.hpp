#pragma once

// REQ-288
// The panes of all simple buildings, for shaders/SimpleFacade.fsh
// (specs/005-building-lod/data-model.md "Window map"): which are lit, and the
// dice of the rooms behind them. A building's window cells lie in one run.

#include <glad/gl.h>

#include <array>
#include <cstdint>
#include <map>
#include <span>

#include <glm/ext/vector_uint2.hpp>

#include "FacadeKinds.hpp"

namespace mechapunk {

// One window cell: for each of its panes
struct WindowCell {
    // 0 is dark; other values name the light's colour and strength.
    std::array<std::uint8_t, kPanesPerCell> light{};
    // As InteriorWindow.fsh rolls them: .x the pane's own, .y the storey and
    // the wall that a hall's bays and light go by.
    std::array<glm::uvec2, kPanesPerCell> dice{};
    bool operator==(const WindowCell&) const = default;
};

// Hands out runs of cells and takes them back.
class CellPlaces {
public:
    // Where a run of `count` cells starts; the first gap that is long enough.
    [[nodiscard]] std::uint32_t Take(std::uint32_t count);
    void Give(std::uint32_t first, std::uint32_t count);
    // All runs in use end before this.
    [[nodiscard]] std::uint32_t End() const { return end_; }

private:
    std::map<std::uint32_t, std::uint32_t> gaps_;  // Length by start; never two in a row.
    std::uint32_t end_{};
};

// The two textures. Must be created and destroyed while the OpenGL context is
// current.
class WindowMap {
public:
    WindowMap();
    ~WindowMap();
    WindowMap(const WindowMap&) = delete;
    WindowMap& operator=(const WindowMap&) = delete;

    // Uploads the cells and says where they start. The textures may be new ones
    // afterwards.
    [[nodiscard]] std::uint32_t Add(std::span<const WindowCell> cells);
    void Remove(std::uint32_t first, std::uint32_t count) { places_.Give(first, count); }
    [[nodiscard]] GLuint Lights() const { return lights_; }
    [[nodiscard]] GLuint Dice() const { return dice_; }

private:
    void Grow(int rows);

    CellPlaces places_;
    GLuint lights_{};  // A texel a cell, a byte a pane.
    GLuint dice_{};    // Four texels a cell.
    int rows_{};
};

}  // namespace mechapunk
