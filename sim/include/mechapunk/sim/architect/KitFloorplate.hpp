#pragma once

// The lot's tiles under a building's masses (mechapunk-buildings): which
// mass holds each tile of one floor, the rectangles a greedy merge gives of
// any tiles, and the lab's hash of a seed and a salt. The builder's edges
// (Edge, EdgesWhere in BuildingKitInternal.hpp) stand on these. The plan
// and its tiles go to the sim together (task S3), and live here in it.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk::kit {

inline std::uint32_t Hash(std::uint64_t seed, std::uint32_t salt) {
    std::uint64_t hash = ((seed + 1) * 0x9E3779B97F4A7C15ULL) + (salt * 0xC2B2AE3D27D4EB4FULL);
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

struct Rect {
    int x0{};
    int x1{};
    int z0{};
    int z1{};
};

// Which mass holds each tile of the lot on one floor (-1: none). The first
// mass in the list wins where two overlap.
class Floorplate {
public:
    Floorplate(int width, int depth) : width_(width), depth_(depth), cells_(static_cast<std::size_t>(width * depth), -1) {}
    Floorplate(const std::vector<Mass>& masses, int width, int depth, std::uint32_t floor) : Floorplate(width, depth) {
        for (int index = static_cast<int>(masses.size()) - 1; index >= 0; --index) {
            const Mass& mass = masses[static_cast<std::size_t>(index)];
            if (floor < mass.firstFloor || floor >= mass.endFloor) {
                continue;
            }
            for (int z = mass.z0; z < mass.z1; ++z) {
                for (int x = mass.x0; x < mass.x1; ++x) {
                    cells_[static_cast<std::size_t>((z * width_) + x)] = index;
                }
            }
        }
    }
    [[nodiscard]] int At(int x, int z) const {
        return x < 0 || z < 0 || x >= width_ || z >= depth_ ? -1 : cells_[static_cast<std::size_t>((z * width_) + x)];
    }
    [[nodiscard]] int Width() const { return width_; }
    [[nodiscard]] int Depth() const { return depth_; }
    [[nodiscard]] bool Empty() const {
        return std::ranges::all_of(cells_, [](int cell) { return cell < 0; });
    }

private:
    int width_;
    int depth_;
    std::vector<int> cells_;
};

// The tiles where `keep` holds, as few rectangles as a greedy merge gives.
template <typename Keep>
std::vector<Rect> RectsWhere(int width, int depth, Keep keep) {
    std::vector<char> used(static_cast<std::size_t>(width * depth), 0);
    std::vector<Rect> rects;
    const auto free = [&](int x, int z) { return keep(x, z) && used[static_cast<std::size_t>((z * width) + x)] == 0; };
    for (int z = 0; z < depth; ++z) {
        for (int x = 0; x < width; ++x) {
            if (!free(x, z)) {
                continue;
            }
            int x1 = x + 1;
            while (x1 < width && free(x1, z)) {
                ++x1;
            }
            int z1 = z + 1;
            while (z1 < depth) {
                bool row = true;
                for (int cx = x; cx < x1 && row; ++cx) {
                    row = free(cx, z1);
                }
                if (!row) {
                    break;
                }
                ++z1;
            }
            for (int cz = z; cz < z1; ++cz) {
                for (int cx = x; cx < x1; ++cx) {
                    used[static_cast<std::size_t>((cz * width) + cx)] = 1;
                }
            }
            rects.push_back({x, x1, z, z1});
        }
    }
    return rects;
}

}  // namespace mechapunk::kit