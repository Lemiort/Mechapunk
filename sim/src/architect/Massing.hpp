#pragma once

// Puts masses on a lot: shared by the styles (BuildingStyles.cpp) and the
// megatower (MegaTower.cpp).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {

class Massing {
public:
    Massing(const KitParams& params, std::vector<Mass>& masses)
        : width_(params.lotWidth), depth_(params.lotDepth), masses_(masses) {}

    void Add(int x0, int x1, int z0, int z1, std::uint32_t first, std::uint32_t end,
             MassKind kind = MassKind::Block) {
        x0 = std::clamp(x0, 0, width_);
        x1 = std::clamp(x1, 0, width_);
        z0 = std::clamp(z0, 0, depth_);
        z1 = std::clamp(z1, 0, depth_);
        if (x1 - x0 >= 2 && z1 - z0 >= 2 && end > first) {
            masses_.push_back({.x0 = x0, .x1 = x1, .z0 = z0, .z1 = z1, .firstFloor = first,
                               .endFloor = end, .kind = kind});
        }
    }
    // A block that wears its own facade.
    void AddFacade(int x0, int x1, int z0, int z1, std::uint32_t first, std::uint32_t end, FacadeKit kit) {
        const std::size_t before = masses_.size();
        Add(x0, x1, z0, z1, first, end);
        if (masses_.size() > before) {
            masses_.back().ownFacade = true;
            masses_.back().facade = kit;
        }
    }
    // A box of `w` by `d` centred on the lot at `cx`, `cz`.
    void Centred(int cx, int cz, int w, int d, std::uint32_t first, std::uint32_t end,
                 MassKind kind = MassKind::Block) {
        Add(cx - (w / 2), cx - (w / 2) + w, cz - (d / 2), cz - (d / 2) + d, first, end, kind);
    }

private:
    int width_;
    int depth_;
    std::vector<Mass>& masses_;
};

// Where a megatower stands: its footprint (`width` by `depth` centred on
// `cx`, `cz`; keep 1 m free round it) from floor `first` to `end`.
struct TowerSite {
    int cx;
    int cz;
    int width;
    int depth;
    std::uint32_t first;
    std::uint32_t end;
};

// A megatower: one mass made of several bodies welded together, so it
// reads as a cluster of towers that is one building. The footprint is cut
// into a grid (2 or 3 a side, mirrored about the middle), each cell a body.
// All bodies share one rhythm: tiers of 8 to 14 floors with 2-floor
// louvred waists between them at the same floors, set 2 m in on outer
// faces. How high each body goes follows the tower's shape (`Ranks`): a
// level, pyramid or ramp drops a whole tier a step; a spiral climbs a few
// floors a step round the ring. Bodies of the same rank standing alike
// share facades and their outer faces' 1 m moves, so a pyramid or a level
// tower is mirrored.
void MegaTower(const KitParams& p, Massing& m, const TowerSite& site, bool offices, std::uint32_t salt);

}  // namespace mechapunk
