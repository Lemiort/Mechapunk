// REQ-277
#include "Figures.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include "AsyncAssetLoader.hpp"
#include "MeshInstanceRenderer.hpp"
#include "RobotStore.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::trial {

namespace {

// A number in [0, 1) of the robot and `salt`, the same on every run.
float Chance(std::size_t index, std::uint32_t salt) {
    std::uint32_t hash =
        static_cast<std::uint32_t>(index) * 2654435761U + salt * 40503U;
    hash ^= hash >> 15U;
    hash *= 2246822519U;
    hash ^= hash >> 13U;
    return static_cast<float>(hash % 65536U) / 65536.0F;
}

float HeadingOf(std::size_t index) {
    return 2.0F * std::numbers::pi_v<float> * Chance(index, 1);
}

class PartFigures final : public Figures {
public:
    PartFigures(RenderAssets& assets, std::size_t robots,
                const std::filesystem::path& directory)
        : robots_(robots) {
        AsyncAssetLoader loader;
        store_ = RobotStore::Enqueue(loader, directory);
        if (!store_) {
            throw std::runtime_error("no robot catalogue");
        }
        for (auto status = loader.GetStatus(); status.done < status.total;
             status = loader.GetStatus()) {
            loader.Poll(32);
            std::this_thread::yield();
        }
        while (!store_->Build(*assets.palette, 8)) {
        }
        if (store_->Crowds() == nullptr) {
            throw std::runtime_error("the robot clips did not load");
        }
        // Each robot wears what the simulation would dress it in.
        sim::WorldState state;
        state.seed = 1;
        for (std::size_t robot = 0; robot < robots_; ++robot) {
            sim::DressRobot(state, sim::EntityId{robot + 1});
        }
        std::vector<std::vector<std::string_view>> worn(robots_);
        for (const sim::Item& item : state.items) {
            worn[item.where.value - 1].push_back(item.design);
        }
        drawn_.resize(robots_);
        looks_.reserve(robots_);
        for (std::size_t robot = 0; robot < robots_; ++robot) {
            looks_.push_back(store_->Looks()->LookOf(worn[robot]));
            if (looks_[robot].empty()) {
                throw std::runtime_error("a robot has no look");
            }
            drawn_[robot] = {
                .id = robot + 1,
                .look = looks_[robot],
                .place = PlaceOf(robot, robots_),
                .heading = HeadingOf(robot),
                .clip = static_cast<std::uint32_t>(
                    robot % store_->ClipSeconds().size())};
        }
    }

    void Submit(RenderQueue& queue, const Camera& camera,
                float seconds) override {
        const glm::vec3& cameraPosition = camera.GetPos();
        const float pixelsPerUnit =
            LodSettings::FromCamera(camera, 1.0F).pixelsPerUnit;
        for (std::size_t robot = 0; robot < robots_; ++robot) {
            const float duration = store_->ClipSeconds()[drawn_[robot].clip];
            drawn_[robot].clipSeconds =
                duration > 0.0F
                    ? std::fmod(seconds + duration * Chance(robot, 5), duration)
                    : 0.0F;
        }
        heights_.assign(store_->PartCount(), 0.0F);
        TallestWearers(drawn_,
                       store_->Crowds()->ViewFrom(cameraPosition,
                                                  pixelsPerUnit, kScale),
                       camera.GetViewProjectionMatrix(), heights_);
        store_->Pictures()->Update(heights_);
        store_->Crowds()->Update(drawn_, cameraPosition, pixelsPerUnit, kScale);
        store_->Crowds()->Submit(queue);
    }

    [[nodiscard]] bool Settled() const override {
        return store_->Pictures()->Settled();
    }
    [[nodiscard]] std::size_t FullParts() const override {
        return store_->Pictures()->FullParts();
    }
    [[nodiscard]] std::size_t CrowdCount() const override {
        return store_->Crowds()->CrowdCount();
    }

private:
    std::size_t robots_;
    std::shared_ptr<RobotStore> store_;
    std::vector<std::vector<RobotPiece>> looks_;
    std::vector<RobotToDraw> drawn_;
    std::vector<float> heights_;
};

}  // namespace

glm::vec3 PlaceOf(std::size_t index, std::size_t count) {
    const auto columns = static_cast<std::size_t>(
        std::ceil(std::sqrt(static_cast<double>(count))));
    const float half = 0.5F * static_cast<float>(columns);
    return glm::vec3{static_cast<float>(index % columns) - half, 0.0F,
                     static_cast<float>(index / columns) - half} *
           (kSpacing * kScale);
}

std::unique_ptr<Figures> MakePartFigures(
    RenderAssets& assets, std::size_t robots,
    const std::filesystem::path& directory) {
    return std::make_unique<PartFigures>(assets, robots, directory);
}

}  // namespace mechapunk::trial
