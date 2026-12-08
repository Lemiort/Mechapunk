#pragma once

// The floors of the lab's shopping centre (LabInteriorMall.cpp): a street
// through every floor behind the atrium, the core and restrooms opening on
// it, shops either side, the anchors at the ends: a supermarket below, a
// department store between, a cinema and a food court on top. Used by the
// workplaces' architect (LabInteriorWork.cpp).

#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

class MallFloors {
public:
    MallFloors(const KitParams& p, const std::vector<Mass>& masses);
    // The core, coreDepth deep, behind the street in the middle; none
    // (empty) where it does not fit the shared tiles.
    [[nodiscard]] kit::Rect Core(const std::vector<char>& shared, int width, int coreDepth) const;
    // A floor's units round the core (empty: a floor without one).
    void Floor(std::uint32_t floor, const kit::Rect& core, LabFloorPlan& plan) const;

private:
    // The ground floor's glass atrium.
    [[nodiscard]] bool Atrium(int x, int z) const;

    const KitParams& p_;
    const std::vector<Mass>& masses_;
    kit::Rect bounds_{};    // The box's tiles.
    std::vector<char> atrium_;
    int street0_{};         // The street's back (z, tiles) ...
    int street1_{};         // ... and front.
    std::uint32_t top_{};   // The top floor of shops.
};

}  // namespace mechapunk
