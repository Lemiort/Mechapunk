// REQ-285
// See Stage.hpp.

#include "Stage.hpp"

#include <algorithm>
#include <chrono>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include <glm/common.hpp>

#include "GraphicsSettings.hpp"
#include "KitLook.hpp"
#include "OrbitCamera.hpp"
#include "RobotStore.hpp"
#include "Screenshot.hpp"
#include "mechapunk/sim/Save.hpp"

namespace mechapunk::trial {
namespace {

using Clock = std::chrono::steady_clock;
constexpr int kWarmupFrames = 10;
constexpr int kMeasuredFrames = 40;

double Median(std::vector<double>& values) {
    std::ranges::sort(values);
    return values[values.size() / 2];
}

}  // namespace

Stage::Stage(const std::filesystem::path& save, const std::filesystem::path& settings, std::filesystem::path out,
             std::uint64_t samples)
    : out_(std::move(out)) {
    auto state = sim::LoadWorldFromFile(save);
    if (!state) {
        throw std::runtime_error(state.error());
    }
    auto world = sim::World::FromState(std::move(*state));
    if (!world) {
        throw std::runtime_error(world.error());
    }
    {
        AsyncAssetLoader loader;
        EnqueueBootAssets(loader, assets_);
        for (;;) {
            loader.Poll(100);
            const auto status = loader.GetStatus();
            if (status.done >= status.total) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
    renderer_ = std::make_unique<GameRenderer>(kWidth, kHeight, &assets_);
    for (const auto& step : renderer_->GlSteps()) {
        step.run();
    }
    renderer_->Resize(kWidth, kHeight);
    renderer_->SetRenderSettings(
        settings.empty() ? GameDefaultRenderSettings()
                         : LoadRenderSettings(settings, GameDefaultRenderSettings()).value_or(GameDefaultRenderSettings()));
    if (assets_.robots) {
        while (!assets_.robots->Build(*renderer_->Assets().palette, 8)) {
        }
    }
    host_ = std::make_unique<SimulationHost>(std::move(*world));
    host_->SetPaused(true);
    while (!(frame_ = host_->LatestFrame())) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    city_ = std::make_unique<CityView>(host_->City(), host_->Seed(), renderer_->Assets(), &assets_);
    cast_ = std::make_unique<RobotCast>(assets_.robots.get());
    city_->cast = cast_.get();
    city_->AddLights(scene_);
    city_->UpdateCity(*frame_->city, frame_->projects);
    renderer_->SetWetness(0.0F);
    batches_ = BuildingTrial::TakeBuildings(*city_, host_->City(), buildings_);

    // A building of each style the city lacks.
    std::set<LabStyle> styles;
    for (const TrialBuilding& building : buildings_) {
        if (samples == 0) {
            styles.insert(building.params.style);
        }
    }
    for (int index = 0; index < kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        if (styles.contains(style)) {
            continue;
        }
        KitParams params = DefaultsOf(style);
        params.seed = samples == 0 ? 7 : samples;
        params = Clamped(params);
        const WindowRoom room = style == LabStyle::Cinema || style == LabStyle::Theater ? WindowRoom::Leisure
                                : style == LabStyle::Mall || style == LabStyle::MiniMarket ? WindowRoom::Shop
                                : style <= LabStyle::TwinTowers                           ? WindowRoom::Home
                                                                                          : WindowRoom::Office;
        const float floors = static_cast<float>(params.floors);
        samples_.push_back(MakeBuilding(1'000'000'000ULL + static_cast<std::uint64_t>(index), params,
                                        [room](std::uint32_t floor) { return floor == 0 ? WindowRoom::Shop : room; },
                                        {.center = {0.0F, 0.0F, 0.0F},
                                         .height = floors * params.floorHeight * kScale,
                                         .floors = params.floors,
                                         .halfWidth = static_cast<float>(params.lotWidth) * 0.5F * kScale,
                                         .halfDepth = static_cast<float>(params.lotDepth) * 0.5F * kScale}));
        // Split as the game splits them.
        const TrialBuilding whole = samples_.back();
        TrialBuilding part = whole;
        TrialBuilding detail = whole;
        detail.pieces = TakeDetail(whole.params, part.pieces);
        const auto all = [](const KitPiece&) { return true; };
        sampleBatches_.Set(whole.id, BuildingTrial::ItemsOf(*city_, part, all), BuildingTrial::ItemsOf(*city_, detail, all));
    }
}

void Stage::Light(double minute, glm::vec3 focus) {
    city_->SyncLights(scene_);
    city_->UpdateLights(scene_, minute, {.building = open_}, focus, 0.0F);
    renderer_->SetSky(CityView::SkyAt(minute, 0.0F));
}

void Stage::SubmitBuildings(Draw draw, const Camera& camera) {
    if (draw == Draw::Levels) {
        batches_.Update(camera.GetPos(), kScale, open_.value);
    }
    for (const auto& [id, entry] : batches_.Entries()) {
        const auto before = levels_.find(id);
        BuildingLevel level = BuildingLevel::Full;
        if (draw == Draw::Levels) {
            // Those that wait to become simple are drawn as medium.
            level = batches_.IsSimple(id) ? BuildingLevel::Simple : std::min(*entry.level, BuildingLevel::Medium);
        } else if (draw == Draw::Medium) {
            const float distance = DistanceToBox(camera.GetPos(), entry.box.min, entry.box.max) / kScale;
            level = LevelAt(distance, before == levels_.end() ? std::nullopt : std::optional{before->second}, false);
        }
        levels_[id] = level;
        const bool left = level == BuildingLevel::Full ? leave_.full : leave_.medium;
        if (level != BuildingLevel::Simple && !left) {
            BuildingBatches::Submit(queue_, entry, PartsAt(level, id == open_.value));
        }
    }
    if (draw == Draw::Levels && !leave_.simple) {
        batches_.Districts()->Submit(queue_);
    }
}

void Stage::Frame(Draw draw, const Camera& camera, double minute, glm::vec3 focus) {
    queue_.Clear();
    cast_->Begin(passing_ > 0.0F ? passing_ : 1.0F / 60.0F, passing_ <= 0.0F, frame_->directory, frame_->talks, tick_.value_or(host_->RenderTick()));
    if (!leave_.rest) {
        city_->robotReach.emplace(camera.GetViewProjectionMatrix(), CityView::SunWay(minute));
        city_->Submit(queue_, *frame_, tick_.value_or(host_->RenderTick()), SelectedCar(car_) ? car_ : Selection{.building = open_, .floor = floor_, .room = room_, .station = station_, .box = box_}, 1.0F, camera.GetPos());
        const ShadowReach reach(camera.GetViewProjectionMatrix(), CityView::SunWay(minute));
        city_->SubmitTrains(queue_, reach);
        if (leave_.city) {
            queue_.Clear();
        }
        if (!leave_.robots) {
            cast_->Submit(queue_, camera, reach);
        }
    }
    Light(minute, focus);
    SubmitBuildings(draw, camera);
    if (tweak_) {
        tweak_(scene_);
    }
    renderer_->Render(scene_, queue_, camera);
    renderer_->Outline({}, city_->Outlined(), camera);
}

Times Stage::Measure(Draw draw, const ViewPoint& view, double minute) {
    levels_.clear();
    std::array<GLuint, 2> stamps{};
    glGenQueries(2, stamps.data());
    std::vector<double> whole;
    std::vector<double> processor;
    std::vector<double> graphics;
    for (int frame = 0; frame < kWarmupFrames + kMeasuredFrames; ++frame) {
        glFinish();
        glQueryCounter(stamps[0], GL_TIMESTAMP);
        const auto start = Clock::now();
        Frame(draw, view.camera, minute, view.focus);
        const auto end = Clock::now();
        glQueryCounter(stamps[1], GL_TIMESTAMP);
        glFinish();
        const auto finished = Clock::now();
        std::array<GLuint64, 2> times{};
        glGetQueryObjectui64v(stamps[0], GL_QUERY_RESULT, &times[0]);
        glGetQueryObjectui64v(stamps[1], GL_QUERY_RESULT, &times[1]);
        if (frame >= kWarmupFrames) {
            whole.push_back(std::chrono::duration<double, std::milli>(finished - start).count());
            processor.push_back(std::chrono::duration<double, std::milli>(end - start).count());
            graphics.push_back(static_cast<double>(times[1] - times[0]) / 1.0e6);
        }
    }
    glDeleteQueries(2, stamps.data());
    const RenderStatistics& drawn = renderer_->GetStatistics();
    return {.whole = Median(whole), .processor = Median(processor), .graphics = Median(graphics), .draws = drawn.drawCalls, .triangles = drawn.trianglesDrawn};
}

void Stage::Alone(const TrialBuilding& building, BuildingLevel level, const Camera& camera, double minute) {
    BuildingBatches simple;
    if (level == BuildingLevel::Simple) {
        BuildingTrial::SetSimple(*city_, building, simple);
        simple.Simplify(building.id);
    }
    for (int frame = 0; frame < 2; ++frame) {
        queue_.Clear();
        Light(minute, building.shape.center);
        queue_.SubmitOpaqueMesh(*renderer_->Assets().plane,
                                Transform{.position = building.shape.center, .rotationDegrees = {0.0F, 0.0F, 0.0F}, .scale = {60.0F, 1.0F, 60.0F}},
                                renderer_->Assets().land);
        if (level == BuildingLevel::Simple) {
            simple.Districts()->Submit(queue_);
        } else {
            const auto& entries = batches_.Entries().contains(building.id) ? batches_.Entries() : sampleBatches_.Entries();
            BuildingBatches::Submit(queue_, entries.at(building.id), PartsAt(level, false));
        }
        renderer_->Render(scene_, queue_, camera);
    }
}

void Stage::Shot(const std::string& name) const {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    if (const auto saved = SaveScreenshot(out_ / (name + ".png"), kWidth, kHeight); !saved) {
        throw std::runtime_error(saved.error());
    }
}

std::vector<ViewPoint> Stage::Views(int divide) const {
    struct Place {
        const char* name;
        float distance;
        float pitch;
    };
    std::vector<ViewPoint> views;
    for (const Place& place : {Place{"city", city_->Extent() * 1.1F, 45.0F}, Place{"district", 15.0F, 35.0F},
                               Place{"low", 6.0F, 12.0F}, Place{"street", 2.0F, 15.0F}}) {
        OrbitCamera orbit(city_->Center(), place.distance);
        orbit.SetPitch(place.pitch);
        views.push_back({.name = place.name, .camera = orbit.MakeCamera(kWidth / divide, kHeight / divide), .focus = orbit.Target()});
    }
    return views;
}

std::map<BuildingLevel, std::size_t> Stage::CountLevels() const {
    std::map<BuildingLevel, std::size_t> counts;
    for (const auto& [id, level] : levels_) {
        ++counts[level];
    }
    return counts;
}

}  // namespace mechapunk::trial
