// REQ-289
// What building changes, fast flights, jumps of the camera and the opening of a
// city cost, with and without simple buildings. See Stage.hpp.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <functional>
#include <memory>
#include <print>
#include <span>
#include <vector>

#include <glm/geometric.hpp>

#include "OrbitCamera.hpp"
#include "Stage.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Metro.hpp"

namespace mechapunk::trial {
namespace {

using glm::vec3;
using Clock = std::chrono::steady_clock;

constexpr int kAverageOf = 60;
constexpr int kRepeats = 4;
constexpr std::size_t kMany = 10;
constexpr float kPicturesPerSecond = 60.0F;
// Game's own keys move this much a second.
constexpr float kPanSteps = 40.0F;

double Since(Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); }

// The game's own view, with its buildings.
class Game {
public:
    explicit Game(Stage& stage) : stage_(stage) {
        glFinish();
        const auto start = Clock::now();
        view_ = std::make_unique<CityView>(stage.host_->City(), stage.host_->Seed(), stage.renderer_->Assets(), &stage.assets_);
        glFinish();
        made = Since(start);
        view_->cast = stage.cast_.get();
        view_->AddLights(scene_);
        city_ = *stage.frame_->city;
        view_->UpdateCity(city_, stage.frame_->projects);
    }

    // A picture, after `change`, until the graphics card is done with it.
    double Picture(const Camera& camera, vec3 focus, const std::function<void()>& change = {}) {
        glFinish();
        const auto start = Clock::now();
        if (change) {
            change();
        }
        updated = Since(start);
        stage_.queue_.Clear();
        stage_.cast_->Begin(1.0F / kPicturesPerSecond, true, stage_.frame_->directory);
        view_->Submit(stage_.queue_, *stage_.frame_, stage_.host_->RenderTick(), selection, 1.0F, camera.GetPos());
        const ShadowReach reach(camera.GetViewProjectionMatrix(), CityView::SunWay(kNoon));
        view_->SubmitTrains(stage_.queue_, reach);
        stage_.cast_->Submit(stage_.queue_, camera, reach);
        view_->SyncLights(scene_);
        view_->UpdateLights(scene_, kNoon, selection, focus, 0.0F);
        stage_.renderer_->SetSky(CityView::SkyAt(kNoon, 0.0F));
        stage_.renderer_->Render(scene_, stage_.queue_, camera);
        glFinish();
        return Since(start);
    }

    double Average(const Camera& camera, vec3 focus) {
        double sum = 0.0;
        for (int picture = -10; picture < kAverageOf; ++picture) {
            const double took = Picture(camera, focus);
            sum += picture < 0 ? 0.0 : took;
        }
        return sum / kAverageOf;
    }

    // With these buildings coming down.
    void Show(const sim::City& city, std::span<const sim::EntityId> demolished = {}) {
        std::vector<sim::Project> projects = *stage_.frame_->projects;
        for (const sim::EntityId building : demolished) {
            projects.push_back({.building = building, .kind = sim::ProjectKind::Demolish});
        }
        std::ranges::sort(projects, {}, &sim::Project::building);
        view_->UpdateCity(city, std::make_shared<const std::vector<sim::Project>>(std::move(projects)));
    }
    [[nodiscard]] const sim::City& City() const { return city_; }
    [[nodiscard]] CityView& View() { return *view_; }

    double made{};
    double updated{};  // Of the last picture: what its change took.
    Selection selection;

private:
    Stage& stage_;
    Scene scene_;
    sim::City city_;
    std::unique_ptr<CityView> view_;
};

// Depots: a line is drawn again with them, so they are measured apart.
std::vector<sim::EntityId> DepotsOf(const sim::City& city) { return sim::LineDepots(city, sim::Metro(city)); }

// The buildings nearest to `meters` from the eye that are in the picture: the
// top, or for a higher building the wall at the height of the eye.
std::vector<sim::EntityId> At(const Stage& stage, const ViewPoint& view, float meters) {
    const vec3 eye = view.camera.GetPos();
    const glm::mat4 toPicture = view.camera.GetViewProjectionMatrix();
    const std::vector<sim::EntityId> depots = DepotsOf(stage.host_->City());
    std::vector<std::pair<float, std::uint64_t>> found;
    for (const TrialBuilding& building : stage.buildings_) {
        const glm::vec4 top = toPicture * glm::vec4((building.low.x + building.high.x) * 0.5F, std::min(building.high.y, eye.y),
                                                    (building.low.z + building.high.z) * 0.5F, 1.0F);
        if (top.w <= 0.0F || std::abs(top.x) > 0.8F * top.w || std::abs(top.y) > 0.8F * top.w ||
            std::ranges::contains(depots, sim::EntityId{building.id})) {
            continue;
        }
        const float distance = DistanceToBox(eye, building.low, building.high) / kScale;
        found.emplace_back(std::abs(distance - meters), building.id);
    }
    std::ranges::sort(found);
    std::vector<sim::EntityId> ids;
    for (std::size_t index = 0; index < std::min(kMany, found.size()); ++index) {
        ids.push_back(sim::EntityId{found[index].second});
    }
    return ids;
}

sim::City Without(const sim::City& city, std::span<const sim::EntityId> ids) {
    sim::City changed = city;
    std::erase_if(changed.buildings, [&](const sim::Building& one) { return std::ranges::contains(ids, one.id); });
    return changed;
}

void ChangeBuildings(Stage& stage, Game& game, const char* what) {
    std::vector<ViewPoint> views = stage.Views();
    struct Place {
        const char* name;
        std::size_t view;
        float meters;
    };
    for (const Place& place : {Place{"near", 3, 60.0F}, Place{"middle", 1, 250.0F}, Place{"far", 1, 600.0F}, Place{"city", 0, 0.0F}}) {
        const ViewPoint& view = views[place.view];
        // In the whole city: those in the middle.
        const float meters = place.meters > 0.0F ? place.meters : glm::distance(view.camera.GetPos(), view.focus) / kScale;
        const auto far = At(stage, view, meters);
        float nearest = 1.0e9F;
        float farthest = 0.0F;
        for (const TrialBuilding& building : stage.buildings_) {
            if (std::ranges::contains(far, sim::EntityId{building.id})) {
                const float distance = DistanceToBox(view.camera.GetPos(), building.low, building.high) / kScale;
                nearest = std::min(nearest, distance);
                farthest = std::max(farthest, distance);
            }
        }
        std::println("{:>7} {:>6}: {} buildings at {:.0f} to {:.0f} m", what, place.name, far.size(), nearest, farthest);
        const double average = game.Average(view.camera, view.focus);
        const auto shot = [&](const char* state) { stage.Shot(std::format("change-{}-{}-{}", place.name, state, what)); };
        shot("before");
        const auto time = [&](const char* change, const std::function<void()>& make, const std::function<void()>& undo, const char* picture) {
            double worst = 0.0;
            double update = 0.0;
            double back = 0.0;
            double backUpdate = 0.0;
            for (int repeat = 0; repeat < kRepeats; ++repeat) {
                const double took = game.Picture(view.camera, view.focus, make);
                update = std::max(update, game.updated);
                worst = std::max(worst, took);
                if (repeat == 0 && picture != nullptr) {
                    shot(picture);
                }
                game.Picture(view.camera, view.focus);
                const double undone = game.Picture(view.camera, view.focus, undo);
                backUpdate = std::max(backUpdate, game.updated);
                back = std::max(back, undone);
                if (repeat == 0 && picture != nullptr) {
                    shot(std::format("{}-back", picture).c_str());
                }
                game.Picture(view.camera, view.focus);
            }
            std::println("{:>7} {:>6} {:>12}: average {:5.1f} ms; {:+6.1f} (change {:5.1f}), back {:+6.1f} (change {:5.1f})", what, place.name,
                         change, average, worst - average, update, back - average, backUpdate);
            std::fflush(stdout);
        };
        const std::span<const sim::EntityId> all(far);
        const auto same = [&] { game.Show(game.City()); };
        const sim::City copy = game.City();
        const sim::City one = Without(copy, all.first(1));
        const sim::City ten = Without(copy, all);
        time("nothing", same, same, nullptr);
        time("1 gone", [&] { game.Show(one); }, same, "gone");
        time("10 gone", [&] { game.Show(ten); }, same, "gone10");
        // To a scaffold, and back as when a site is finished.
        time("1 scaffold", [&] { game.Show(copy, all.first(1)); }, same, "scaffold");
        time("10 scaffold", [&] { game.Show(copy, all); }, same, nullptr);
        time("1 open", [&] { game.selection.building = all.front(); }, [&] { game.selection.building = {}; }, "open");
    }
}

// The camera's own fastest moves, and a jump across the city.
// Every building alone, without its picture: what finishing it from its
// scaffold takes, what adding it takes, and the same for a line's depot.
void ChangeEach(Game& game) {
    const sim::City city = game.City();
    const std::vector<sim::EntityId> depots = DepotsOf(city);
    const auto timed = [](const std::function<void()>& change) {
        glFinish();
        const auto start = Clock::now();
        change();
        glFinish();
        return Since(start);
    };
    const auto print = [](const char* change, std::vector<double> times) {
        std::ranges::sort(times);
        std::println("  each {:>12}: {} times, {:.1f} ms in the middle, {:.1f} at 99 of 100, {:.1f} the longest; {} over 10", change, times.size(),
                     times[times.size() / 2], times[times.size() * 99 / 100], times.back(),
                     std::ranges::count_if(times, [](double time) { return time > 10.0; }));
        std::fflush(stdout);
    };
    std::vector<double> finished;
    std::vector<double> added;
    std::vector<double> depot;
    for (std::size_t index = 0; index < city.buildings.size(); ++index) {
        const sim::EntityId id = city.buildings[index].id;
        const bool isDepot = std::ranges::contains(depots, id);
        if (!isDepot) {
            game.Show(city, std::span(&id, 1));
            finished.push_back(timed([&] { game.Show(city); }));
        }
        if (isDepot || index % 5 == 0) {
            game.Show(Without(city, std::span(&id, 1)));
            (isDepot ? depot : added).push_back(timed([&] { game.Show(city); }));
        }
    }
    print("finished", finished);
    print("added", added);
    print("depot added", depot);
}

void MoveFast(Stage& stage, Game& game, const char* what) {
    for (const float distance : {2.0F, 6.0F, 15.0F, 40.0F}) {
        OrbitCamera orbit(game.View().Center(), distance);
        orbit.SetPitch(20.0F);
        orbit.Pan(0.0F, -120.0F * kPanSteps / kPicturesPerSecond);
        std::vector<double> times;
        for (int picture = -10; picture < 240; ++picture) {
            if (picture >= 0) {
                orbit.Pan(0.0F, kPanSteps / kPicturesPerSecond);
            }
            const double took = game.Picture(orbit.MakeCamera(kWidth, kHeight), orbit.Target());
            if (picture >= 0) {
                times.push_back(took);
            }
        }
        // Against its neighbours: the view itself changes along the way.
        double jolt = 0.0;
        for (std::size_t index = 5; index + 5 < times.size(); ++index) {
            std::vector<double> around(times.begin() + static_cast<std::ptrdiff_t>(index) - 5, times.begin() + static_cast<std::ptrdiff_t>(index) + 6);
            std::ranges::sort(around);
            jolt = std::max(jolt, times[index] - around[5]);
        }
        std::ranges::sort(times);
        std::println("{:>7} flying at {:5.0f} m/s: {:5.1f} ms in the middle, {:5.1f} at 99 of 100, {:5.1f} the longest; {:4.1f} over its neighbours",
                     what, distance * 0.02F * kPanSteps / kScale, times[times.size() / 2], times[times.size() * 99 / 100], times.back(), jolt);
    }
    const std::vector<ViewPoint> views = stage.Views();
    double worst = 0.0;
    for (int repeat = 0; repeat < kRepeats; ++repeat) {
        for (const std::size_t to : {0U, 3U}) {
            const ViewPoint& view = views[to];
            const double jump = game.Picture(view.camera, view.focus);
            worst = std::max(worst, jump - game.Average(view.camera, view.focus));
        }
    }
    std::println("{:>7} jump between city and street: {:+.1f} ms over the average there", what, worst);
}

}  // namespace

void MeasureChanges(Stage& stage) {
    RenderAssets& assets = stage.renderer_->Assets();
    const auto facades = assets.facades;
    for (const bool simple : {false, true, false, true}) {
        assets.facades = simple ? facades : nullptr;
        Game game(stage);
        const ViewPoint view = stage.Views()[1];
        const double first = game.Picture(view.camera, view.focus);
        std::println("{:>7} opening: the view in {:.0f} ms, the first picture in {:.0f}, then {:.1f}", simple ? "levels" : "medium", game.made, first,
                     game.Average(view.camera, view.focus));
        std::fflush(stdout);
    }
    for (const bool simple : {false, true}) {
        assets.facades = simple ? facades : nullptr;
        Game game(stage);
        const char* const what = simple ? "levels" : "medium";
        MoveFast(stage, game, what);
        ChangeBuildings(stage, game, what);
        if (simple) {
            ChangeEach(game);
        }
    }
    assets.facades = facades;
}

}  // namespace mechapunk::trial
