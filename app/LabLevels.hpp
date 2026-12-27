#pragma once

// REQ-294
// The medium and the simple form of the lab's finished building, made and
// drawn as the game makes and draws them; the full level is the lab's own.

#include <memory>
#include <span>
#include <string>
#include <vector>

#include "BuildingDistricts.hpp"
#include "BuildingKit.hpp"
#include "GameRenderer.hpp"
#include "LabBuilding.hpp"
#include "MeshBatch.hpp"
#include "ModelCache.hpp"
#include "RenderQueue.hpp"

namespace mechapunk {

class LabLevels {
public:
    // Makes both forms of the building of `pieces`, in place of the ones before.
    void Make(const KitParams& params, std::span<const KitPiece> pieces, const LabLook& look, ModelCache& models,
              RenderAssets& assets, float unitsPerMeter);
    void Clear();
    // False when a wall has no facade tile, or the tiles did not load.
    [[nodiscard]] bool HasSimple() const noexcept { return simple_ != nullptr; }
    // Why there is no simple form; empty when there is one.
    [[nodiscard]] const std::string& WhyNot() const noexcept { return whyNot_; }
    // Queues level 1 (medium) or 2 (simple).
    void Submit(RenderQueue& queue, int level) const;

private:
    std::vector<MeshBatch> medium_;
    std::unique_ptr<BuildingDistricts> simple_;
    std::string whyNot_;
};

}  // namespace mechapunk
