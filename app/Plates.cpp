// Floor plates as rectangles and outlines (task R, step R2): see Plates.hpp.

#include "Plates.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

namespace mechapunk {

namespace {

constexpr float kHalfWidth = 13.0F;

}  // namespace

float CoreWest(sim::CorePlace core) {
    return core == sim::CorePlace::West ? -kHalfWidth : -kCoreWidthMeters * 0.5F;
}

float CoreEast(sim::CorePlace core) {
    return CoreWest(core) + kCoreWidthMeters;
}

float CoreMiddle(sim::CorePlace core) {
    return CoreWest(core) + (kCoreWidthMeters * 0.5F);
}

float ArmStart(sim::CorePlace core, std::uint32_t arm) {
    return arm == 0 ? CoreEast(core) : CoreWest(core);
}

float ArmDirection(std::uint32_t arm) {
    return arm == 0 ? 1.0F : -1.0F;
}

std::vector<PlateRect> RectsOf(const sim::FloorPlate& plate, sim::CorePlace core) {
    std::vector<PlateRect> rects;
    const bool slim = plate.slimCore;
    rects.push_back({.x0 = CoreWest(core),
                     .x1 = CoreEast(core),
                     .z0 = slim ? kSlimCoreBack : -kPlateHalfDepth,
                     .z1 = slim ? kSlimCoreFront : kPlateHalfDepth,
                     .kind = RectKind::Core});
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        const auto front = static_cast<float>(plate.bays.at(arm * 2));
        const auto back = static_cast<float>(plate.bays.at((arm * 2) + 1));
        const float longest = std::max(front, back);
        if (longest == 0.0F) {
            continue;
        }
        const float start = ArmStart(core, arm);
        const float direction = ArmDirection(arm);
        const auto span = [&](float bays) {
            const float end = start + (direction * bays * kBayMeters);
            return std::pair{std::min(start, end), std::max(start, end)};
        };
        if (front > 0.0F) {
            const auto [x0, x1] = span(front);
            rects.push_back({.x0 = x0, .x1 = x1, .z0 = 0.0F, .z1 = kPlateHalfDepth,
                             .kind = RectKind::Front, .arm = arm});
        }
        if (back > 0.0F) {
            const auto [x0, x1] = span(back);
            rects.push_back({.x0 = x0, .x1 = x1, .z0 = -kPlateHalfDepth, .z1 = 0.0F,
                             .kind = RectKind::Back, .arm = arm});
        }
        const auto [x0, x1] = span(longest);
        rects.push_back({.x0 = x0, .x1 = x1, .z0 = -kGalleryFace, .z1 = kGalleryFace,
                         .kind = RectKind::Corridor, .arm = arm});
    }
    return rects;
}

std::vector<OutsideWall> OutlineOf(const sim::FloorPlate& plate, sim::CorePlace core) {
    const std::vector<PlateRect> rects = RectsOf(plate, core);
    // Every rectangle edge cut at every other edge's ends, then the pieces
    // with the inside on one side only are outside walls.
    std::set<float> xs;
    std::set<float> zs;
    for (const PlateRect& rect : rects) {
        xs.insert({rect.x0, rect.x1});
        zs.insert({rect.z0, rect.z1});
    }
    const std::vector<float> xv(xs.begin(), xs.end());
    const std::vector<float> zv(zs.begin(), zs.end());
    const auto inside = [&](float x, float z) {
        return std::ranges::any_of(rects, [&](const PlateRect& rect) {
            return x > rect.x0 && x < rect.x1 && z > rect.z0 && z < rect.z1;
        });
    };
    const auto coreAt = [&](float x, float z) {
        const PlateRect& c = rects.front();
        return x > c.x0 && x < c.x1 && z > c.z0 && z < c.z1;
    };
    constexpr float kNudge = 0.01F;
    std::vector<OutsideWall> pieces;
    // Walls along x, at each z line, cell by cell.
    for (const float z : zv) {
        for (std::size_t i = 0; i + 1 < xv.size(); ++i) {
            const float mid = (xv[i] + xv[i + 1]) * 0.5F;
            const bool below = inside(mid, z - kNudge);
            const bool above = inside(mid, z + kNudge);
            if (below != above) {
                const float out = above ? -1.0F : 1.0F;
                const float inZ = z - (out * kNudge);
                pieces.push_back({.x0 = xv[i], .z0 = z, .x1 = xv[i + 1], .z1 = z,
                                  .outX = 0.0F, .outZ = out,
                                  .core = coreAt(mid, inZ),
                                  .gallery = std::abs(z) < kGalleryFace + 0.01F});
            }
        }
    }
    // Walls along z, at each x line.
    for (const float x : xv) {
        for (std::size_t i = 0; i + 1 < zv.size(); ++i) {
            const float mid = (zv[i] + zv[i + 1]) * 0.5F;
            const bool west = inside(x - kNudge, mid);
            const bool east = inside(x + kNudge, mid);
            if (west != east) {
                const float out = east ? -1.0F : 1.0F;
                pieces.push_back({.x0 = x, .z0 = zv[i], .x1 = x, .z1 = zv[i + 1],
                                  .outX = out, .outZ = 0.0F,
                                  .core = coreAt(x - (out * kNudge), mid),
                                  .gallery = false});
            }
        }
    }
    // Join pieces that continue one another with the same facing and kind.
    std::vector<OutsideWall> walls;
    for (const OutsideWall& piece : pieces) {
        if (!walls.empty()) {
            OutsideWall& last = walls.back();
            const bool continues = last.outX == piece.outX && last.outZ == piece.outZ &&
                                   last.core == piece.core && last.gallery == piece.gallery &&
                                   last.x1 == piece.x0 && last.z1 == piece.z0;
            if (continues) {
                last.x1 = piece.x1;
                last.z1 = piece.z1;
                continue;
            }
        }
        walls.push_back(piece);
    }
    return walls;
}

std::vector<float> WindowsAlong(const OutsideWall& wall, sim::CorePlace core) {
    std::vector<float> middles;
    const bool alongX = wall.z0 == wall.z1;
    const float start = alongX ? wall.x0 : wall.z0;
    const float end = alongX ? wall.x1 : wall.z1;
    const float length = end - start;
    if (length < 1.0F) {
        return middles;
    }
    if (alongX && !wall.core) {
        // The middle of each bay, counting bays out from the core.
        const float origin = wall.x0 >= CoreEast(core) ? CoreEast(core) : CoreWest(core);
        const float first = std::ceil(((start - origin) / kBayMeters) - 0.5F);
        for (float bay = first;; bay += 1.0F) {
            const float middle = origin + ((bay + 0.5F) * kBayMeters);
            if (middle > end - 0.8F) {
                break;
            }
            if (middle > start + 0.8F) {
                middles.push_back(middle - start);
            }
        }
        return middles;
    }
    // Evenly between the places where corridor walls meet a wall along z,
    // so no window falls on one.
    std::vector<float> cuts{start, end};
    if (!alongX) {
        for (const float z : {-kGalleryFace, kGalleryFace}) {
            if (z > start + 0.5F && z < end - 0.5F) {
                cuts.push_back(z);
            }
        }
        std::ranges::sort(cuts);
    }
    for (std::size_t piece = 1; piece < cuts.size(); ++piece) {
        const float from = cuts[piece - 1];
        const float span = cuts[piece] - from;
        if (span < 1.8F) {
            continue;
        }
        const int count = std::max(1, static_cast<int>(std::lround(span / kBayMeters)));
        for (int index = 0; index < count; ++index) {
            middles.push_back((from - start) + (span * (static_cast<float>(index) + 0.5F) /
                                                static_cast<float>(count)));
        }
    }
    return middles;
}

}  // namespace mechapunk
