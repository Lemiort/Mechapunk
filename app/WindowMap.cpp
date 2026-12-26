// REQ-288
// See WindowMap.hpp.

#include "WindowMap.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

namespace mechapunk {
namespace {

constexpr int kCellsAcross = 2048;
constexpr int kFirstRows = 32;
constexpr int kPanes = static_cast<int>(kPanesPerCell);

GLuint MakeTexture(GLenum format, int width, int height) {
    GLuint texture = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &texture);
    glTextureStorage2D(texture, 1, format, width, height);
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return texture;
}

}  // namespace

std::uint32_t CellPlaces::Take(std::uint32_t count) {
    const auto gap = std::ranges::find_if(gaps_, [count](const auto& one) { return one.second >= count; });
    if (gap == gaps_.end()) {
        const std::uint32_t first = end_;
        end_ += count;
        return first;
    }
    const auto [first, length] = *gap;
    gaps_.erase(gap);
    if (length > count) {
        gaps_.emplace(first + count, length - count);
    }
    return first;
}

void CellPlaces::Give(std::uint32_t first, std::uint32_t count) {
    if (count == 0) {
        return;
    }
    auto gap = gaps_.emplace(first, count).first;
    if (const auto next = std::next(gap); next != gaps_.end() && gap->first + gap->second == next->first) {
        gap->second += next->second;
        gaps_.erase(next);
    }
    if (gap != gaps_.begin()) {
        const auto before = std::prev(gap);
        if (before->first + before->second == gap->first) {
            before->second += gap->second;
            gaps_.erase(gap);
            gap = before;
        }
    }
    if (gap->first + gap->second == end_) {
        end_ = gap->first;
        gaps_.erase(gap);
    }
}

WindowMap::WindowMap() { Grow(kFirstRows); }

WindowMap::~WindowMap() {
    glDeleteTextures(1, &lights_);
    glDeleteTextures(1, &dice_);
}

void WindowMap::Grow(int rows) {
    const GLuint lights = MakeTexture(GL_RGBA8UI, kCellsAcross, rows);
    const GLuint dice = MakeTexture(GL_RG32UI, kCellsAcross * kPanes, rows);
    if (rows_ > 0) {
        glCopyImageSubData(lights_, GL_TEXTURE_2D, 0, 0, 0, 0, lights, GL_TEXTURE_2D, 0, 0, 0, 0, kCellsAcross, rows_, 1);
        glCopyImageSubData(dice_, GL_TEXTURE_2D, 0, 0, 0, 0, dice, GL_TEXTURE_2D, 0, 0, 0, 0, kCellsAcross * kPanes, rows_, 1);
        glDeleteTextures(1, &lights_);
        glDeleteTextures(1, &dice_);
    }
    lights_ = lights;
    dice_ = dice;
    rows_ = rows;
}

std::uint32_t WindowMap::Add(std::span<const WindowCell> cells) {
    const std::uint32_t first = places_.Take(static_cast<std::uint32_t>(cells.size()));
    const int needed = (static_cast<int>(places_.End()) + kCellsAcross - 1) / kCellsAcross;
    if (needed > rows_) {
        Grow(std::max(needed, rows_ * 2));
    }
    std::vector<std::array<std::uint8_t, kPanesPerCell>> lights;
    std::vector<std::array<glm::uvec2, kPanesPerCell>> dice;
    lights.reserve(cells.size());
    dice.reserve(cells.size());
    for (const WindowCell& cell : cells) {
        lights.push_back(cell.light);
        dice.push_back(cell.dice);
    }
    // Row by row, as a run may go on in the next.
    for (std::size_t done = 0; done < cells.size();) {
        const int at = static_cast<int>(first + done);
        const int x = at % kCellsAcross;
        const int count = std::min(kCellsAcross - x, static_cast<int>(cells.size() - done));
        glTextureSubImage2D(lights_, 0, x, at / kCellsAcross, count, 1, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, &lights[done]);
        glTextureSubImage2D(dice_, 0, x * kPanes, at / kCellsAcross, count * kPanes, 1, GL_RG_INTEGER, GL_UNSIGNED_INT, &dice[done]);
        done += static_cast<std::size_t>(count);
    }
    return first;
}

}  // namespace mechapunk
