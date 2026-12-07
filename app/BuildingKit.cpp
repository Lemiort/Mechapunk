// The building lab's generator: the masses of a style, cut into floors on the
// lot's 1 m grid, and each floor built from elemental pieces along the
// outline of its tiles (the builder is in BuildingKitInternal.hpp). See
// BuildingKit.hpp.

#include "BuildingKit.hpp"

#include <vector>

#include "BuildingKitInternal.hpp"

namespace mechapunk {

std::vector<KitPiece> GenerateBuilding(const KitParams& params) {
    std::vector<KitPiece> pieces;
    const KitParams clamped = Clamped(params);
    if (clamped.floors == 0) {
        return pieces;
    }
    kit::Builder(clamped, pieces).Build();
    return pieces;
}

}  // namespace mechapunk
