#pragma once

// REQ-289
// What the buildings that are about to be drawn look like, worked out on all
// processor cores, so that several buildings changing at once, or a city being
// opened, wait for the slowest building and not for the sum of them.

#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "KitLook.hpp"
#include "ShopSigns.hpp"
#include "SimpleBuilding.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

struct KitPlan {
    std::vector<KitDraw> pieces;
    std::vector<KitDraw> detail;  // The trim, which the medium level leaves out.
    std::optional<SimpleForm> simple;
    std::vector<ShopSign> signs;
    Facades facades;  // Only when a tile is missing, to name it.
};

struct KitSite {
    const sim::Building* building{};
    Placement placement;
};

class KitPlans {
public:
    // Without `tiles` there are no simple forms.
    void Prepare(std::span<const KitSite> sites, const KitMeshes& meshes, const TileCatalogue* tiles);
    // Of a building that was prepared; each once.
    [[nodiscard]] KitPlan Take(sim::EntityId building);

private:
    std::unordered_map<std::uint64_t, KitPlan> plans_;
};

}  // namespace mechapunk
