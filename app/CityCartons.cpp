// The goods in store of the open building, as cartons: a warehouse's on its
// racks (CartonShelves.hpp), those of its other rooms on their shelves and
// floors (CartonRooms.hpp).
// REQ-329 REQ-334

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

#include "CartonRooms.hpp"
#include "CartonShelves.hpp"
#include "CityViewInternal.hpp"

namespace mechapunk {

void CityView::SubmitCartons(RenderQueue& queue, const WorldFrame& frame, const BuildingShape& shape, std::uint32_t floor) {
    const sim::Building* building = city_.FindBuilding(sim::EntityId{interior_->building});
    if (building == nullptr || frame.warehouses == nullptr || frame.stores == nullptr || frame.idleCouriers == nullptr) {
        return;
    }
    OpenInterior::Stored stored{.floor = floor, .racks = {}, .goods = {}};
    // Of this minute if the player watches the building, else of the last ten.
    // REQ-348
    const bool now = frame.openedBuilding == building->id;
    const auto& warehouses = now ? frame.opened.warehouses : *frame.warehouses;
    const auto& stores = now ? frame.opened.rooms : *frame.stores;
    if (const auto racks = warehouses.find(interior_->building); racks != warehouses.end()) {
        stored.racks = racks->second;
    }
    for (const sim::Room& room : building->rooms) {
        // Of the other floors only makers' goods can be seen, in the hall.
        const auto store = stores.find(room.id.value);
        if (store != stores.end() && (room.floor == floor || room.kind == sim::RoomKind::Workspace)) {
            stored.goods.rooms.emplace_back(*store);
        }
        if (const auto idle = frame.idleCouriers->find(room.id.value); room.floor == floor && idle != frame.idleCouriers->end()) {
            stored.goods.empties.emplace_back(room.id.value, idle->second * frame.settings.delivery.loadUnits / kCartonUnits);
        }
    }
    // In a fast city the stock changes with every picture; five times a second is
    // enough to see it, and laying the boxes takes a while.
    const auto clock = std::chrono::steady_clock::now();
    const bool sameFloor = interior_->stored && interior_->stored->floor == floor;
    if (interior_->stored != stored && (!sameFloor || clock - interior_->laid >= std::chrono::milliseconds(200))) {
        interior_->laid = clock;
        interior_->boxes.clear();
        // REQ-357
        const auto seen = [&](const CartonLoad& load) {
            for (SeenBox& box : SeenBoxesOf(load, floor)) {
                box.position = ShapeToWorld(shape, box.position);
                box.yawDegrees += ShapeYawDegrees(shape);
                interior_->boxes.push_back(box);
            }
        };
        const InteriorReplan& replan = interior_->replan;
        std::vector<KitDraw> draws;
        if (stored.racks) {
            // All the building's racks share its stock; those above the open
            // floor are not seen.
            std::vector<KitPiece> racks;
            for (std::size_t at = 0; at < replan.floorRead.size(); ++at) {
                std::ranges::copy_if(replan.reads.at(replan.floorRead.at(at)).pieces, std::back_inserter(racks),
                                     [&](const KitPiece& piece) { return piece.floor == at && piece.ornament == Ornament::Rack; });
            }
            CartonLoad load = CartonsOn(racks, *stored.racks);
            NumberBoxes(load, building->id, *stored.racks);
            std::erase_if(load.cartons, [&](const PlacedCarton& carton) { return carton.floor > floor; });
            std::erase_if(load.pallets, [&](const LoadedPallet& pallet) { return pallet.floor > floor; });
            seen(load);
            draws = CartonDraws(load);
        }
        if (stored.goods != StoredGoods{}) {
            const CartonLoad load = CartonsInRooms(*building, replan, interior_->massing, RoomsOn(building->id, floor), floor, stored.goods);
            seen(load);
            std::ranges::move(CartonDraws(load), std::back_inserter(draws));
        }
        interior_->cartons = InteriorBatches(draws, shape);
        interior_->stored = std::move(stored);
    }
    for (const MeshBatch& batch : interior_->cartons) {
        queue.SubmitOpaqueBatch(batch);
    }
    // Drawn once more for its outline alone.
    const SeenBox* box = selectedBox_ ? FindBox(*selectedBox_) : nullptr;
    const Mesh* mesh = box != nullptr ? kitMeshes_.at(static_cast<std::size_t>(box->ornament)).get() : nullptr;
    if (mesh != nullptr) {
        outline_.SubmitOpaqueMesh(*mesh, {.position = box->position, .rotationDegrees = {0.0F, box->yawDegrees, 0.0F}, .scale = glm::vec3(kS)},
                                  assets_.palette->Get(glm::vec3(1.0F)));
    }
}

std::span<const MeshRenderCommand> CityView::Outlined() const {
    return selectedCar_ && !IsIntercity(*selectedCar_) ? trains_.Outlined() : outline_.GetDepthMeshes();
}

const SeenBox* CityView::FindBox(const BoxId& box) const {
    if (!interior_) {
        return nullptr;
    }
    const auto found = std::ranges::find(interior_->boxes, box, &SeenBox::id);
    return found != interior_->boxes.end() ? &*found : nullptr;
}

}  // namespace mechapunk
