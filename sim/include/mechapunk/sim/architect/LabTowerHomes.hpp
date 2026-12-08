#pragma once

// The floors of the lab's towers of homes, the point tower and the tower
// cluster (LabInteriorTower.cpp): where the core stands, the corridors on
// each floor, the homes off them out to the windows, store rooms where no
// window is. Used by the workplaces' architect (LabInteriorWork.cpp), which
// lays out the podium and the machine floors.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

class TowerHomes {
public:
    // coreDepth: the core's depth in tiles.
    TowerHomes(const KitParams& p, int coreDepth);
    // Of the places the core fits in the tiles every floor shares (the
    // middle, the corners and the middles of the sides), the one whose
    // floors lay out best; shapes: each floor of homes' tiles (a mask over
    // the lot) and how many floors have it.
    [[nodiscard]] kit::Rect Core(const std::vector<char>& shared, const std::map<std::vector<char>, int>& shapes, kit::Rect core);
    // One floor of homes round the core; top: the highest floor of homes.
    void Floor(const kit::Rect& core, const std::vector<char>& mask, LabFloorPlan& plan, bool top);

private:
    // A floor's corridors: one before the core and one behind (-1: none),
    // and the side of the core the link between them runs (-1 or 1).
    struct Corridors {
        int front{-1};
        int back{-1};
        int side{0};
    };
    // The best corridors for a floor round this core, and their score.
    float Search(const kit::Rect& core, const std::vector<char>& mask, Corridors& best);
    // Lays the floor out on these corridors; with no plan only scores it.
    // False where they don't fit the floor.
    bool Layout(const kit::Rect& core, const std::vector<char>& mask, const Corridors& choice, LabFloorPlan* plan, bool top,
                float& score);
    [[nodiscard]] bool CoreFits(const std::vector<char>& shared, int x0, int z0, int width) const;
    [[nodiscard]] bool Room(const std::vector<char>& mask, int x, int z) const;
    [[nodiscard]] std::size_t Cell(int x, int z) const { return static_cast<std::size_t>((z * p_.lotWidth) + x); }
    // Tenants' store rooms off a corridor, about 6 m wide each.
    static void Lockers(const LabRect& rect, bool doorOnPlusZ, LabFloorPlan& plan, std::uint8_t facade);
    // A store room: walled round; with a door on the corridor (its +z side)
    // or none (a riser). facade: its sides on an outside wall.
    static void Store(const LabRect& rect, LabFloorPlan& plan, bool door, std::uint8_t facade = 0);

    const KitParams& p_;
    int coreDepth_;
    std::array<int, 4> remaining_{};
    float shallowest_{0.0F};  // The least depth a studio needs (m).
    std::map<std::vector<char>, Corridors> chosen_;
};

}  // namespace mechapunk
