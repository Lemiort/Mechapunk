// Where panorama glass turns an outside corner (BuildingKit.hpp,
// KeepTurningCorners): the room drawn behind such a pane ends in the next
// wall's glazing (InteriorWindows.hpp).

#include <algorithm>
#include <cmath>
#include <vector>

#include "BuildingKit.hpp"

namespace mechapunk {

namespace {

// A panorama pane's flagged end, where it says its glass turns a corner.
struct CornerEnd {
    KitPiece* pane;
    bool high;
    bool alongX;
    float x, z;
};

}  // namespace

void KeepTurningCorners(std::vector<KitPiece>& pieces) {
    std::vector<CornerEnd> ends;
    for (KitPiece& piece : pieces) {
        if (piece.kind != PieceKind::Panorama) {
            continue;
        }
        const bool alongX = piece.maximum.x - piece.minimum.x > piece.maximum.z - piece.minimum.z;
        const float x = (piece.minimum.x + piece.maximum.x) * 0.5F;
        const float z = (piece.minimum.z + piece.maximum.z) * 0.5F;
        for (const bool high : {false, true}) {
            if (high ? piece.cornerHigh : piece.cornerLow) {
                const float end = high ? (alongX ? piece.maximum.x : piece.maximum.z)
                                       : (alongX ? piece.minimum.x : piece.minimum.z);
                ends.push_back({&piece, high, alongX, alongX ? end : x, alongX ? z : end});
            }
        }
    }
    for (const CornerEnd& end : ends) {
        const bool met = std::ranges::any_of(ends, [&](const CornerEnd& other) {
            return other.pane->floor == end.pane->floor && other.alongX != end.alongX &&
                   std::abs(other.x - end.x) < 0.15F && std::abs(other.z - end.z) < 0.15F;
        });
        if (!met) {
            (end.high ? end.pane->cornerHigh : end.pane->cornerLow) = false;
        }
    }
}

}  // namespace mechapunk
