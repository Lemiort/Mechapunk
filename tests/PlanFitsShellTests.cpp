// The rooms a building's floors are planned with stand inside the shell the
// city draws round them: every unit of each floor's plan lies within the
// masses (all but open parking decks) `MassingOf` gives the drawn params on that
// floor. The city draws the shell from `PlanParamsOf` and the inside from the
// interior params (`HabitatPlanParams`, `WorkplacePlanParams`), as the view's
// re-plan does (app/InteriorCut.cpp).

#include <gtest/gtest.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

mechapunk::KitParams InteriorParamsOf(const sim::Building& building) {
    if (building.kind != sim::BuildingKind::Habitat) {
        return mechapunk::WorkplacePlanParams(building);
    }
    mechapunk::KitParams params =
        mechapunk::HabitatPlanParams(building, sim::city_build::kHabitatDemand);
    if (sim::construction::IsDormitorySite(building)) {
        params.style = mechapunk::LabStyle::Dorm;
        params = mechapunk::Clamped(params);
    }
    return params;
}

// Whether the point stands inside a mass standing on the floor.
bool InShell(const std::vector<mechapunk::Mass>& masses, std::uint32_t floor, float x, float z) {
    for (const mechapunk::Mass& mass : masses) {
        if (mass.kind != mechapunk::MassKind::Open && mass.firstFloor <= floor && floor < mass.endFloor &&
            x >= static_cast<float>(mass.x0) && x <= static_cast<float>(mass.x1) &&
            z >= static_cast<float>(mass.z0) && z <= static_cast<float>(mass.z1)) {
            return true;
        }
    }
    return false;
}

}  // namespace

// REQ-092
TEST(PlanFitsShell, EveryFloorPlanStandsInsideTheDrawnShell) {
    std::uint32_t checked = 0;
    std::uint32_t outside = 0;
    std::ostringstream report;
    for (const std::uint64_t seed : {1ULL, 2ULL, 3ULL}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 3000});
        for (const sim::Building& building : world.State().city.buildings) {
            const mechapunk::KitParams shell = mechapunk::PlanParamsOf(building);
            const mechapunk::KitParams inner = InteriorParamsOf(building);
            const std::vector<mechapunk::Mass> masses = mechapunk::MassingOf(shell);
            const mechapunk::LabInterior interior = mechapunk::PlanInterior(inner);
            for (const mechapunk::LabFloorPlan& plan : interior.floors) {
                ++checked;
                bool fits = true;
                mechapunk::LabRect in{};
                for (const mechapunk::LabUnit& unit : plan.units) {
                    const mechapunk::LabRect& r = unit.rect;
                    for (const float x : {r.x0 + 0.1F, r.x1 - 0.1F}) {
                        for (const float z : {r.z0 + 0.1F, r.z1 - 0.1F}) {
                            if (fits && !InShell(masses, plan.floor, x, z)) {
                                fits = false;
                                in = r;
                            }
                        }
                    }
                }
                if (!fits) {
                    if (++outside <= 20) {
                        report << building.name << " (seed " << seed << ", style "
                               << static_cast<int>(shell.style) << " vs " << static_cast<int>(inner.style)
                               << ", lot " << shell.lotWidth << "x" << shell.lotDepth << " vs "
                               << inner.lotWidth << "x" << inner.lotDepth << ", floors " << shell.floors
                               << " vs " << inner.floors << ") floor " << plan.floor << " inside "
                               << in.x0 << ".." << in.x1 << " x " << in.z0 << ".." << in.z1 << "\n";
                    }
                }
            }
        }
    }
    EXPECT_GT(checked, 0U);
    EXPECT_EQ(outside, 0U) << outside << " of " << checked << " floors stand outside the shell:\n"
                           << report.str();
}
