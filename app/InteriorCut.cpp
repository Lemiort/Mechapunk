// The cutaway's re-plan and cut (task S6, step S6b). See InteriorCut.hpp.

#include "InteriorCut.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <ranges>

#include "LabInterior.hpp"
#include "StreetFront.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace mechapunk {
namespace {

// A floor whose read no recorded demand names yet.
constexpr std::size_t kNoRead = std::numeric_limits<std::size_t>::max();

// The lot's half-extents a read's pieces and unit rects are shifted by, the
// way `GenerateBuilding` centres its interior (BuildingKit.cpp:27-30).
glm::vec3 LotShift(const KitParams& params) {
    return {static_cast<float>(params.lotWidth) * 0.5F, 0.0F,
            static_cast<float>(params.lotDepth) * 0.5F};
}

}  // namespace

InteriorReplan ReplanInterior(const sim::Building& building,
                              std::span<const sim::Project> projects, bool withPieces) {
    InteriorReplan replan;
    // The height the site will reach: the floors standing plus the nights it
    // has left, one floor a night (`raiseFloor`, Construction.cpp:158-163).
    // The height is invariant through the build - a night adds one floor and
    // drops one day - so the re-plan stands at the very height the cut read.
    const auto project = std::ranges::lower_bound(
        projects, building.id, std::less{}, &sim::Project::building);
    const bool rising = project != projects.end() && project->building == building.id;
    replan.target = rising ? building.floors + project->daysLeft : building.floors;
    if (!HasKit(building.style)) {
        return replan;  // No plan to read, so no floor of it (REQ-304).
    }
    // The plan is read of the building as it will stand, a copy at the target
    // height, since the params read the floors (`raiseFloor`).
    sim::Building target = building;
    target.floors = replan.target;
    // A dormitory's read is forced to the lab's dorm the way `raiseFloor`
    // forces it (Construction.cpp:183-186) and generation does (a dormitory
    // site's name carries the prefix, `IsDormitorySite`).
    const bool dormitory = sim::construction::IsDormitorySite(building);
    const auto readWith = [&](const KitParams& params) {
        InteriorRead read;
        read.params = params;
        read.interior = PlanInterior(params);
        for (LabFloorPlan& plan : read.interior.floors) {
            SetTrades(building, plan);  // REQ-335
        }
        if (!withPieces) {
            replan.reads.push_back(std::move(read));
            return;
        }
        BuildInterior(read.params, read.interior, read.pieces);
        const glm::vec3 shift = LotShift(params);
        for (KitPiece& piece : read.pieces) {
            piece.minimum -= shift;
            piece.maximum -= shift;
        }
        replan.reads.push_back(std::move(read));
    };
    if (building.kind == sim::BuildingKind::Habitat) {
        // One read per distinct demand the floors were cut with, in the
        // order the building records them (sorted by floor); a generated
        // building records none and its single read is the generation demand
        // (`MakeHabitat`, CityBuildings.cpp:162).
        std::vector<std::array<std::uint16_t, 4>> demands;
        if (building.floorDemand.empty()) {
            demands.push_back(sim::city_build::kHabitatDemand);
        } else {
            for (const sim::FloorDemand& recorded : building.floorDemand) {
                if (std::ranges::find(demands, recorded.demand) == demands.end()) {
                    demands.push_back(recorded.demand);
                }
            }
        }
        for (const std::array<std::uint16_t, 4>& demand : demands) {
            KitParams params = HabitatPlanParams(target, demand);
            if (dormitory) {
                params.style = LabStyle::Dorm;
                params = Clamped(params);
            }
            readWith(params);
        }
        // Per standing floor, the read its plan was cut with: the read of the
        // demand the building recorded for it. A floor with no recorded
        // demand - the site office of a rising site, which keeps its ground
        // floor for its office alone (Construction.cpp:191-192) - takes the
        // read of the lowest recorded floor.
        replan.floorRead.assign(building.floors, kNoRead);
        std::size_t lowest = 0;
        bool haveLowest = false;
        for (const sim::FloorDemand& recorded : building.floorDemand) {
            if (recorded.floor >= building.floors) {
                continue;
            }
            const auto found = std::ranges::find(demands, recorded.demand);
            const std::size_t read =
                static_cast<std::size_t>(std::distance(demands.begin(), found));
            replan.floorRead.at(recorded.floor) = read;
            if (!haveLowest) {
                // Sorted by floor: the first recorded floor is the lowest.
                lowest = read;
                haveLowest = true;
            }
        }
        for (std::size_t& floor : replan.floorRead) {
            if (floor == kNoRead) {
                floor = haveLowest ? lowest : 0;
            }
        }
    } else {
        // A workplace reads once, at the target height, with no demand
        // (`raiseFloor`'s else branch, Construction.cpp:213-215).
        readWith(WorkplacePlanParams(target));
        replan.floorRead.assign(building.floors, 0);
    }
    return replan;
}

std::vector<KitPiece> CutPieces(std::span<const KitPiece> pieces, std::uint32_t open,
                                const KitParams& params, const KitMeshes& meshes) {
    std::vector<KitPiece> shown;
    // The lab's cut (`Regenerate`, BuildingLab.cpp:341-359), rule for rule.
    const float cut = (static_cast<float>(open) * params.floorHeight) +
                      params.slabThickness + kLabCutHeight;
    for (const KitPiece& piece : PartedAtDoors(pieces, open)) {
        const auto ornament = static_cast<std::size_t>(piece.ornament);
        const bool loaded = meshes.bounds.at(ornament).has_value();
        // An ornament cannot be cut: it goes with its floor, but the open
        // floor keeps its furniture, its street doors in their frames and its
        // stair.
        const bool whole = piece.kind == PieceKind::Furniture || piece.door || piece.stair;
        if (loaded && (piece.floor > open ||
                       (piece.floor == open && !whole))) {
            continue;
        }
        const bool openFurniture = piece.floor == open && whole;
        KitPiece cutPiece = piece;
        if (piece.floor >= open && !openFurniture) {
            // The open floor is cut at the lab's height; everything above it
            // goes.
            if (GoneAbove(piece, open, cut)) {
                continue;
            }
            cutPiece.maximum.y = std::min(cutPiece.maximum.y, cut);
        }
        shown.push_back(cutPiece);
    }
    return shown;
}

LabRect UnitRectOf(const InteriorReplan& replan, std::uint32_t floor, std::uint32_t unit) {
    if (floor >= replan.floorRead.size()) {
        return {};
    }
    const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
    // The plan holds only floors with rooms, each naming its floor; the floor
    // may be absent (a workplace's machine floor holds none).
    for (const LabFloorPlan& plan : read.interior.floors) {
        if (plan.floor != floor) {
            continue;
        }
        if (unit >= plan.units.size()) {
            return {};
        }
        LabRect rect = plan.units.at(unit).rect;
        const glm::vec3 shift = LotShift(read.params);
        rect.x0 -= shift.x;
        rect.x1 -= shift.x;
        rect.z0 -= shift.z;
        rect.z1 -= shift.z;
        return rect;
    }
    return {};
}

const LabFloorPlan* FloorPlanOf(const InteriorReplan& replan, std::uint32_t floor) {
    if (floor >= replan.floorRead.size()) {
        return nullptr;
    }
    const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
    const auto found = std::ranges::find(read.interior.floors, floor, &LabFloorPlan::floor);
    return found != read.interior.floors.end() ? &*found : nullptr;
}

}  // namespace mechapunk
