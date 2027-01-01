// REQ-155
// See TrainModels.hpp.

#include "TrainModels.hpp"

#include <exception>
#include <optional>
#include <string>
#include <utility>

#include <spdlog/spdlog.h>

#include "JoinedCopies.hpp"
#include "RouteWalks.hpp"

namespace mechapunk {
namespace {

// How opaque a train's window is: the tinted glass mirrors the city by
// day, with a hint of the lit saloon showing through at night.

std::optional<ModelData> ModelOf(const std::string& path, const BootAssets* prepared) {
    // The boot's store first (task AH4), else the synchronous import. A loss
    // of the store's already drew this file's warning when the boot's task
    // failed, so only a load with nothing prepared warns.
    if (const ModelData* data = PreparedModel(prepared, path); data != nullptr) {
        return *data;
    }
    try {
        return LoadModelData(path);
    } catch (const std::exception& error) {
        if (prepared == nullptr) {
            spdlog::warn("train model {} not loaded: {}", path, error.what());
        }
        return std::nullopt;
    }
}

}  // namespace

void TrainModels::Load(const RenderAssets& assets, const BootAssets* prepared) {
    loaded_ = true;
    const gsl_lite::not_null<std::shared_ptr<Material>> ground{assets.ground};
    for (std::size_t index = 0; index < kTrainPieces; ++index) {
        const auto kind = static_cast<TrainPiece>(index);
        std::optional<ModelData> model = ModelOf(ModelPath("metro", TrainPieceName(kind)), prepared);
        // A piece not loaded is left out of the car; the rest still draw.
        if (!model) {
            continue;
        }
        Piece& piece = pieces_.at(index);
        const TrainPieceLook look = TrainPieceLookOf(kind);
        piece.glass = look.glass;
        piece.material = look.glow == glm::vec3(0.0F)
                             ? assets.palette->Get(look.color, look.finish, look.pattern)
                             : assets.palette->GetGlowing(look.color, look.glow, look.finish);
        if (kind == TrainPiece::Seat || kind == TrainPiece::Door) {
            piece.joined = std::make_unique<Mesh>(ground, JoinedCopies(*model, CarPlaces(kind, route_detail::kDrawnSeats, route_detail::kDrawnStanding)));
        }
        piece.mesh = std::make_unique<Mesh>(ground, *std::move(model));
    }
}

void TrainModels::Submit(RenderQueue& queue, const ShadowReach& reach, const RenderAssets& assets,
                         const BootAssets* prepared, float unit) {
    if (!loaded_) {
        Load(assets, prepared);
    }
    outlined_.Clear();
    const auto submit = [&](const PosedCar& car, const Piece& piece, const Mesh* mesh, const Transform& transform) {
        if (mesh == nullptr) {
            return;
        }
        if (car.selected) {
            outlined_.SubmitOpaqueMesh(*mesh, transform, piece.material);
        }
        if (piece.glass) {
            queue.SubmitTransparentMesh(*mesh, transform, piece.material, kTrainGlassOpacity);
        } else {
            queue.SubmitOpaqueMesh(*mesh, transform, piece.material);
        }
    };
    for (const PosedCar& car : cars_) {
        if (!reach.Needs(CarBounds(car.position, unit))) {
            continue;
        }
        const bool closed = car.slideLeft <= 0.0F && car.slideRight <= 0.0F;
        const PropFrame frame{.origin = car.position, .forward = car.forward};
        const Transform whole{.position = car.position,
                              .rotationDegrees = {frame.TiltDegrees(), frame.YawDegrees(), 0.0F},
                              .scale = glm::vec3(unit)};
        for (const TrainPiece kind : {TrainPiece::Seat, TrainPiece::Door}) {
            if (kind == TrainPiece::Seat || closed) {
                const Piece& piece = pieces_.at(static_cast<std::size_t>(kind));
                submit(car, piece, piece.joined.get(), whole);
            }
        }
        for (const TrainDraw& draw : CarDraws(car.position, car.forward, car.turned, car.slideLeft, car.slideRight,
                                              car.lamps, 0, route_detail::kDrawnStanding, unit, car.rolledMeters)) {
            if (closed && draw.piece == TrainPiece::Door) {
                continue;
            }
            const Piece& piece = pieces_.at(static_cast<std::size_t>(draw.piece));
            submit(car, piece, piece.mesh.get(), draw.transform);
        }
    }
}

}  // namespace mechapunk
