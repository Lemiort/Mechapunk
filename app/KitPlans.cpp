// REQ-289
// See KitPlans.hpp.

#include "KitPlans.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <future>
#include <thread>
#include <utility>

#include "BuildingBatches.hpp"
#include "BuildingKit.hpp"
#include "FacadeKinds.hpp"
#include "InteriorWindows.hpp"
#include "StreetDoor.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk {
namespace {

KitPlan PlanKit(const KitSite& site, const KitMeshes& meshes, const TileCatalogue* tiles) {
    KitPlan plan;
    if (!HasKit(site.building->style)) {
        return plan;  // Drawn by a file of its own (REQ-304).
    }
    const KitParams params = DrawnParamsOf(*site.building);
    // REQ-116
    std::vector<KitPiece> pieces = GenerateBuilding(params);
    plan.signs = ShopSignsOf(*site.building, params, pieces);
    // Before the pieces are parted, as the facades name them by place.
    if (tiles != nullptr) {
        const auto room = [&site](std::uint32_t floor) { return WindowRoomOf(*site.building, floor); };
        Facades facades = FacadesOf(params, pieces, room);
        plan.simple = MakeSimpleForm(params, pieces, facades, *tiles, meshes);
        if (plan.simple) {
            LightWindows(*plan.simple, params, pieces, facades, site.placement);
        } else {
            plan.facades = std::move(facades);
        }
    }
    // REQ-286
    const std::vector<KitPiece> detail = TakeDetail(params, pieces);
    plan.pieces = LookOf(pieces, params.seed, meshes);
    plan.detail = LookOf(detail, params.seed, meshes);
    return plan;
}

}  // namespace

void KitPlans::Prepare(std::span<const KitSite> sites, const KitMeshes& meshes, const TileCatalogue* tiles) {
    std::vector<KitPlan> plans(sites.size());
    std::atomic<std::size_t> next{0};
    const auto work = [&] {
        for (std::size_t index = next++; index < sites.size(); index = next++) {
            plans[index] = PlanKit(sites[index], meshes, tiles);
        }
    };
    // This thread works too, so one building starts no other.
    const std::size_t cores = std::max(1U, std::thread::hardware_concurrency());
    std::vector<std::future<void>> helpers;
    for (std::size_t helper = 1; helper < std::min(cores, sites.size()); ++helper) {
        helpers.push_back(std::async(std::launch::async, work));
    }
    work();
    for (std::future<void>& helper : helpers) {
        helper.get();
    }
    for (std::size_t index = 0; index < sites.size(); ++index) {
        plans_.insert_or_assign(sites[index].building->id.value, std::move(plans[index]));
    }
}

KitPlan KitPlans::Take(sim::EntityId building) { return std::move(plans_.extract(building.value).mapped()); }

}  // namespace mechapunk
