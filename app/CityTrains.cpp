// The metro's trains as drawn (task T, step T3): each car from the models of
// task T1 (TrainLook.hpp), the doors on the platform's side sliding open at a
// stop, a seat at each drawn seated place and the lamps at the cabs.

#include <exception>
#include <string>

#include <spdlog/spdlog.h>

#include "BootAssets.hpp"
#include "CityView.hpp"
#include "CityViewInternal.hpp"
#include "RouteWalks.hpp"
#include "TrainLook.hpp"

namespace mechapunk {
namespace {

// How opaque a train's window is: the tinted glass mirrors the city by
// day, with a hint of the lit saloon showing through at night.
constexpr float kTrainGlassOpacity = 0.6F;

}  // namespace

void CityView::LoadTrainMeshes() {
    trainLoaded_ = true;
    for (std::size_t index = 0; index < kTrainPieces; ++index) {
        const std::string name = ModelPath("metro", TrainPieceName(static_cast<TrainPiece>(index)));
        // The boot's store first (task AH4), as the kit's and the parts':
        // its ModelData when the piece was enqueued and imported, else the
        // synchronous import. A loss of the store's already drew this
        // file's warning when the boot's task failed, so the fallback
        // draws none; with nothing prepared the warning is today's.
        try {
            trainMeshes_.at(index) = ModelMesh(assets_.ground, name, prepared_);
        } catch (const std::exception& error) {
            // A piece not loaded is left out of the car; the rest still draw.
            if (prepared_ == nullptr) {
                spdlog::warn("train model {} not loaded: {}", name, error.what());
            }
        }
    }
}

void CityView::SubmitTrains(RenderQueue& queue, double renderTick) {
    if (!trainLoaded_) {
        LoadTrainMeshes();
    }
    // The lights of this frame's cars, lit by UpdateLights (CityLights.cpp).
    trainBeams_.clear();
    trainSaloons_.clear();
    for (const sim::TrainState& state : metro_.TrainsAt(renderTick)) {
        const TrainPose train = TrainPoseOf(state);
        // How far it has rolled the way it faces: along the line while it
        // runs, along its way while it goes in or out of the depot. The
        // wheels turn with it (a jump when it turns round, standing).
        const double rolled = state.phase == sim::TrainState::Phase::Running && !state.onDepotWay
                                  ? (state.towardEnd ? state.meters : -state.meters)
                                  : state.alongMm * 0.001 * (state.depotBackward ? -1.0 : 1.0);
        const bool running = state.phase == sim::TrainState::Phase::Running;
        const LineFrame frame = FrameOf(state.line);
        // The doors on the platform's side slide open while it stands there.
        // REQ-156
        const vec3 right = RightOf(train.forward);
        const bool platformRight =
            glm::dot(frame.across * static_cast<float>(state.side), right) > 0.0F;
        const float slide = running ? static_cast<float>(state.doors) * kDoorSlideMeters : 0.0F;
        // Head lamps at the driving end and tail lamps at the other, out of
        // the depot; a train reversing in a tail track changes them over. The
        // car ahead (`cars` back) has its cab ahead, the other is turned.
        // REQ-158
        const bool frontDrives = state.cabAhead >= 0.0;
        const bool lit = state.phase != sim::TrainState::Phase::InDepot;
        for (std::size_t index = 0; index < train.cars.size(); ++index) {
            const CarPose& car = train.cars.at(index);
            const bool ahead = index + 1 == train.cars.size();
            const CarLamps lamps = !lit ? CarLamps::None
                                   : ahead == frontDrives ? CarLamps::Head
                                                          : CarLamps::Tail;
            if (lit) {
                const CarLights lights = CarLightsOf(car.position, car.forward, !ahead, kS);
                trainSaloons_.push_back(lights.saloon);
                if (lamps == CarLamps::Head) {
                    trainBeams_.push_back(lights);
                }
            }
            for (const TrainDraw& draw :
                 CarDraws(car.position, car.forward, !ahead, platformRight ? 0.0F : slide,
                          platformRight ? slide : 0.0F, lamps, route_detail::kDrawnSeats,
                          route_detail::kDrawnStanding, kS, static_cast<float>(rolled))) {
                const Mesh* mesh = trainMeshes_.at(static_cast<std::size_t>(draw.piece)).get();
                if (mesh == nullptr) {
                    continue;
                }
                const TrainPieceLook look = TrainPieceLookOf(draw.piece);
                const auto material = look.glow == vec3(0.0F)
                                          ? assets_.palette->Get(look.color, look.finish, look.pattern)
                                          : assets_.palette->GetGlowing(look.color, look.glow, look.finish);
                if (look.glass) {
                    queue.SubmitTransparentMesh(*mesh, draw.transform, material, kTrainGlassOpacity);
                } else {
                    queue.SubmitOpaqueMesh(*mesh, draw.transform, material);
                }
            }
        }
    }
}

}  // namespace mechapunk
