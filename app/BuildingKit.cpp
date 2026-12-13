// The building lab's generator: the masses of a style, cut into floors on the
// lot's 1 m grid, and each floor built from elemental pieces along the
// outline of its tiles (the builder is in BuildingKitInternal.hpp). See
// BuildingKit.hpp.

#include "BuildingKit.hpp"

#include <vector>

#include "BuildingKitInternal.hpp"
#include "LabInterior.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

std::vector<KitPiece> GenerateBuilding(const KitParams& params) {
    std::vector<KitPiece> pieces;
    const KitParams clamped = Clamped(params);
    if (clamped.floors == 0) {
        return pieces;
    }
    kit::Builder(clamped, pieces).Build();
    KeepTurningCorners(pieces);
    if (clamped.interiors && HasInterior(clamped.style)) {
        std::vector<KitPiece> inside;
        BuildInterior(clamped, PlanInterior(clamped), inside);
        // Centred on the lot like the rest.
        const glm::vec3 shift{static_cast<float>(clamped.lotWidth) * 0.5F, 0.0F, static_cast<float>(clamped.lotDepth) * 0.5F};
        for (KitPiece& piece : inside) {
            piece.minimum -= shift;
            piece.maximum -= shift;
            pieces.push_back(piece);
        }
    }
    return pieces;
}

}  // namespace mechapunk
