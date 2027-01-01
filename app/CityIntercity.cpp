// REQ-308
// The central station and the intercity line in the city: the hall on its lot,
// the viaduct to the tunnel mouth at the edge of the ground, and the train on
// it (StationHall.hpp, IntercityTrain.hpp and IntercityWay.hpp say how they look).

#include "CityView.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>

#include <spdlog/spdlog.h>

#include "CityMetroInternal.hpp"
#include "IntercityTrain.hpp"
#include "IntercityWay.hpp"
#include "RobotCast.hpp"
#include "StationHall.hpp"

namespace mechapunk {

namespace {

constexpr double kSampleMm = 2000.0;
constexpr double kPierEveryMm = 20000.0;
constexpr float kTrackDeckMeters = 3.6F;

// The hall's lamps, hung over the platforms and the hall's floor, in meters
// about the middle of its lot.
constexpr float kLampMeters = 9.0F;  // Over what it lights.
constexpr float kLampOverPlatform = kStationPlatformMeters + kLampMeters;
constexpr float kLampOverStairs = (kStationPlatformMeters * 0.5F) + kLampMeters;
constexpr std::array kHallLamps{vec3{-13.0F, kLampOverPlatform, -8.0F}, vec3{13.0F, kLampOverPlatform, -8.0F},
                                vec3{0.0F, kLampOverPlatform, 10.0F},   vec3{-13.0F, kLampOverPlatform, 28.0F},
                                vec3{13.0F, kLampOverPlatform, 28.0F},  vec3{0.0F, kLampOverPlatform, 46.0F},
                                vec3{-11.0F, kLampOverStairs, -42.0F},  vec3{11.0F, kLampOverStairs, -42.0F}};

vec3 ToView(const sim::TrackPose& pose) {
    return vec3{static_cast<float>(pose.x), static_cast<float>(pose.y), static_cast<float>(pose.z)} * kS;
}

}  // namespace

const Mesh* CityView::NamedMesh(const std::string& name) {
    if (name.empty()) {
        return assets_.cube.get();
    }
    auto [found, fresh] = namedMeshes_.try_emplace(name);
    if (fresh) {
        try {
            found->second = ModelMesh(assets_.ground, name + ".obj", prepared_);
        } catch (const std::exception& error) {
            spdlog::warn("model {}.obj not loaded: {}", name, error.what());
        }
    }
    return found->second.get();
}

std::optional<CityView::PlacedDraw> CityView::PlacedOf(const ObjectDraw& draw, vec3 origin) {
    const Mesh* mesh = NamedMesh(draw.mesh);
    if (mesh == nullptr) {
        return std::nullopt;
    }
    PlacedDraw placed{.item = {.mesh = mesh,
                               .transform = draw.transform,
                               .material = draw.glow == vec3(0.0F)
                                               ? assets_.palette->Get(draw.color, draw.finish, draw.pattern)
                                               : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish)},
                      .opacity = draw.glass ? draw.opacity : 1.0F};
    placed.item.transform.position = origin + (draw.transform.position * kS);
    placed.item.transform.scale *= kS;
    return placed;
}

void CityView::AddStation() {
    const auto station = city_.centre ? shapes_.find(city_.centre->station.value) : shapes_.end();
    if (station == shapes_.end()) {
        return;
    }
    // Its front looks north at the square, as the hall is modelled. The vault
    // goes under the station's own id, so that it is off while the hall is open.
    for (const bool vault : {false, true}) {
        BatchApart(vault ? station->first : kStationBatch, [&] {
            for (const ObjectDraw& draw : StationHallDraws(false)) {
                if (OfTheVault(draw) != vault) {
                    continue;
                }
                if (std::optional<PlacedDraw> placed = PlacedOf(draw, station->second.center)) {
                    if (draw.glass) {
                        placed->vault = vault;
                        stationPanes_.push_back(std::move(*placed));
                    } else {
                        statics_.push_back(std::move(placed->item));
                    }
                }
            }
        });
    }
    for (const vec3& lamp : kHallLamps) {
        streetLamps_.push_back({.bulb = station->second.center + (lamp * kS), .above = kLampMeters * kS});
    }
}

void CityView::AddIntercityTrack() {
    if (!city_.intercity) {
        return;
    }
    const sim::Guideway& track = city_.intercity->track;
    float farEnd = 0.0F;
    for (const sim::TrackPoint& node : track.nodes) {
        farEnd = std::max(farEnd, static_cast<float>(node.z) * 0.001F);
    }
    // The ground's edge as DrawGround lays it.
    const float ground = ((center_.z + (extent_ * 0.5F)) / kS) + kGroundBeyondMeters;
    const std::vector<float> streets = StreetsAcross(city_);
    tunnelMouth_ = TunnelMouth(ground, farEnd, streets);
    // The hall draws its own stretch, up to the end of the lot.
    const float hall = city_.centre ? (shapes_.at(city_.centre->station.value).center.z / kS) + kStationPlatformTo : 0.0F;
    const auto inStreet = [&](const vec3& at) {
        return std::ranges::any_of(streets, [&](float street) { return std::abs((at.z / kS) - street) < kStreetClearMeters; });
    };
    for (std::uint32_t index = 0; index < track.segments.size(); ++index) {
        const sim::TrackMove move{.segment = index, .forward = true};
        const auto length = static_cast<double>(track.segments[index].lengthMm);
        const auto at = [&](double mm) { return ToView(sim::PoseAt(track, move, mm)); };
        const auto pieces = static_cast<std::size_t>(std::max(1.0, std::ceil(length / kSampleMm)));
        const auto drawn = [&](const vec3& from, const vec3& to) {
            return to.z / kS > hall + 0.01F && from.z / kS < tunnelMouth_ + (kPortalMeters * 0.5F);
        };
        vec3 last = at(0.0);
        for (std::size_t piece = 1; piece <= pieces; ++piece) {
            const vec3 next = at(length * static_cast<double>(piece) / static_cast<double>(pieces));
            if (drawn(last, next)) {
                const vec3 from{last.x, last.y, std::max(last.z, hall * kS)};
                const vec3 overlap = glm::normalize(next - from) * (0.2F * kS);
                AddInfra(ViaductBetween(from, next + overlap, kTrackDeckMeters, kS));
                AddRailsBetween(from, next);
            }
            last = next;
        }
        // The crossovers lie between the tracks' own piers.
        const bool straight = track.nodes[track.segments[index].from.node].x == track.nodes[track.segments[index].to.node].x;
        for (double mm = kPierEveryMm * 0.5; straight && mm < length; mm += kPierEveryMm) {
            const vec3 top = at(mm);
            if (top.z / kS < hall + 3.0F || top.z / kS > tunnelMouth_ - 3.0F || inStreet(top)) {
                continue;
            }
            for (const InfraItem& item : PierUnder(top, {0.0F, 0.0F, 1.0F}, kDeckThickness, kS)) {
                AddInfra(item);
            }
        }
    }
    const sim::LandRect& strip = city_.centre->strip;
    const vec3 mouth{static_cast<float>(strip.x0 + strip.x1) * 0.5F * kS, 0.0F, tunnelMouth_ * kS};
    for (const ObjectDraw& draw : PortalDraws()) {
        if (std::optional<PlacedDraw> placed = PlacedOf(draw, mouth)) {
            statics_.push_back(std::move(placed->item));
        }
    }
}

// REQ-344
std::optional<vec3> CityView::IntercityPosition(const TrainCar& car, double renderTick) const {
    if (!city_.intercity || car.car >= kIntercityCars.size()) {
        return std::nullopt;
    }
    const auto train = sim::IntercityTrainAt(*city_.intercity, intercityTimes_,
                                             std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay)));
    if (!train || train->train != car.train) {
        return std::nullopt;
    }
    return PosesOf(*city_.intercity, *train, tunnelMouth_).at(IntercityCarNumber(*train, car.car)).position * kS;
}

FloorPlace CityView::PlaceOf(const TrainCar& car, double renderTick) const {
    const auto at = IsIntercity(car) ? IntercityPosition(car, renderTick) : std::nullopt;
    const auto station = city_.centre ? shapes_.find(city_.centre->station.value) : shapes_.end();
    if (!at || station == shapes_.end() || at->z > station->second.center.z + (kStationPlatformTo * kS)) {
        return {};
    }
    return {.building = city_.centre->station};
}

void CityView::SubmitIntercity(RenderQueue& queue, const WorldFrame& frame, RobotCast* cast, double renderTick) {
    const auto submit = [&](const PlacedDraw& draw) {
        if (draw.opacity < 1.0F) {
            queue.SubmitTransparentMesh(*draw.item.mesh, draw.item.transform, draw.item.material, draw.opacity);
        } else {
            queue.SubmitOpaqueMesh(*draw.item.mesh, draw.item.transform, draw.item.material);
        }
    };
    intercityOutline_.Clear();
    const bool open = city_.centre && openBuilding_ == city_.centre->station;
    for (const PlacedDraw& pane : stationPanes_) {
        if (!open || !pane.vault) {
            submit(pane);
        }
    }
    if (!city_.intercity) {
        return;
    }
    const auto train = sim::IntercityTrainAt(*city_.intercity, frame.settings.intercity,
                                             std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay)));
    if (!train) {
        return;
    }
    const IntercityPoses cars = PosesOf(*city_.intercity, *train, tunnelMouth_);
    const TrainChoice choice = ChoiceOf(*train);
    for (const ObjectDraw& draw : IntercityDraws(cars, choice)) {
        if (const std::optional<PlacedDraw> placed = PlacedOf(draw, vec3(0.0F))) {
            submit(*placed);
        }
    }
    // For clicks, and the outline of the selected car.
    // REQ-344
    for (std::uint32_t index = 0; index < cars.size(); ++index) {
        if (cars.at(index).hidden) {
            continue;
        }
        const TrainCar car{.line = kIntercityLine, .train = train->train, .car = IntercityCarNumber(*train, index)};
        drawnCars_.push_back({.car = car,
                              .pose = {.position = cars.at(index).position * kS, .forward = cars.at(index).forward},
                              .box = IntercityCarBox(index)});
        if (car != selectedCar_) {
            continue;
        }
        IntercityPoses alone = cars;
        for (std::uint32_t other = 0; other < alone.size(); ++other) {
            alone.at(other).hidden = other != index;
        }
        for (const ObjectDraw& draw : IntercityDraws(alone, choice)) {
            if (const std::optional<PlacedDraw> placed = PlacedOf(draw, vec3(0.0F))) {
                intercityOutline_.SubmitOpaqueMesh(*placed->item.mesh, placed->item.transform, placed->item.material);
            }
        }
    }
    // Those still aboard: a frame of the minute before may be shown with the
    // train at its stand already.
    // REQ-310
    if (cast != nullptr && frame.expected != nullptr && train->phase != sim::IntercityTrain::Phase::Leaving) {
        const sim::Tick day = sim::DayNumber(static_cast<sim::Tick>(renderTick));
        for (const NewcomerFrame& newcomer : *frame.expected) {
            if (newcomer.day != day || newcomer.train != train->train || cars.at(newcomer.car).hidden) {
                continue;
            }
            const IntercitySeat seat = SeatOf(cars.at(newcomer.car), newcomer.car, newcomer.place);
            cast->Add(newcomer.id.value, RobotAct::Sitting, seat.position * kS,
                      glm::degrees(std::atan2(seat.facing.x, seat.facing.z)), kS, false);
        }
    }
    // Lit with the metro's trains (CityLights.cpp).
    const TrainLamps lamps = IntercityLampsOf(cars, choice);
    for (const vec3& saloon : lamps.saloons) {
        trainSaloons_.push_back(saloon * kS);
    }
    for (const CarLights& beam : lamps.beams) {
        trainBeams_.push_back({.headlamp = beam.headlamp * kS, .beamTarget = beam.beamTarget * kS, .saloon = beam.saloon * kS});
    }
}

}  // namespace mechapunk
