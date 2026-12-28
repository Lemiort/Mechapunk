// REQ-113
// See StreetFront.hpp.

#include "StreetFront.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "BuildingKitInternal.hpp"

namespace mechapunk {

StreetSpot StreetSpotFor(const KitParams& params, float want, float half) {
    const std::vector<Mass> masses = MassingOf(params);
    const kit::Floorplate plate(masses, params.lotWidth, params.lotDepth, 0);
    // The run of wall nearest the street at `want`.
    const int column = std::clamp(static_cast<int>(std::floor(want)), 0, params.lotWidth - 1);
    const auto front = [&](int x) {
        int line = params.lotDepth;
        while (line > 0 && plate.At(x, line - 1) < 0) {
            --line;
        }
        return line;
    };
    const int line = front(column);
    if (line == 0) {
        return {.x = want, .line = static_cast<float>(params.lotDepth)};
    }
    const int mass = plate.At(column, line - 1);
    const auto same = [&](int x) {
        return x >= 0 && x < params.lotWidth && front(x) == line && plate.At(x, line - 1) == mass;
    };
    int first = column;
    int end = column + 1;
    while (same(first - 1)) {
        --first;
    }
    while (same(end)) {
        ++end;
    }
    const auto a0 = static_cast<float>(first);
    const auto length = static_cast<float>(end - first);
    const auto at = static_cast<float>(line);
    if (length < 2.0F * half) {
        return {.x = a0 + (length * 0.5F), .line = at};
    }
    // Deck access has no pillars, and its doors stand where the homes' do.
    if (params.style == LabStyle::Gallery) {
        return {.x = std::clamp(want, a0 + half, a0 + length - half), .line = at};
    }
    // The bays as the wall is built (Builder::Bays), half a pillar at each end.
    const int bays = std::max(1, static_cast<int>(std::lround(length / std::max(params.bayWidth, 1.0F))));
    const float bay = length / static_cast<float>(bays);
    const float clear = (params.pierWidth * 0.5F) + half;
    float best = want;
    float nearest = -1.0F;
    for (int index = 0; index < bays; ++index) {
        const float from = a0 + (bay * static_cast<float>(index));
        const float middle = from + (bay * 0.5F);
        // A front's last pillars stand whole inside its ends.
        const float low = from + clear + (index == 0 ? params.pierWidth * 0.5F : 0.0F);
        const float high = from + bay - clear - (index == bays - 1 ? params.pierWidth * 0.5F : 0.0F);
        const float x = low < high ? std::clamp(want, low, high) : middle;
        if (const float distance = std::abs(x - want); nearest < 0.0F || distance < nearest) {
            nearest = distance;
            best = x;
        }
    }
    return {.x = best, .line = at};
}

std::vector<KitPiece> PartedAtDoors(std::span<const KitPiece> pieces, std::uint32_t open) {
    std::vector<KitPiece> parted;
    parted.reserve(pieces.size());
    for (const KitPiece& piece : pieces) {
        if (piece.floor != open || piece.doorTo <= piece.doorFrom) {
            parted.push_back(piece);
            continue;
        }
        const float from = piece.minimum.x + piece.doorFrom;
        const float to = piece.minimum.x + piece.doorTo;
        const auto part = [&](float low, float high, bool door) {
            if (high - low > 1e-3F) {
                parted.push_back(piece);
                parted.back().minimum.x = low;
                parted.back().maximum.x = high;
                parted.back().door = door;
            }
        };
        part(piece.minimum.x, from, false);
        part(std::max(from, piece.minimum.x), std::min(to, piece.maximum.x), true);
        part(to, piece.maximum.x, false);
    }
    return parted;
}

}  // namespace mechapunk
