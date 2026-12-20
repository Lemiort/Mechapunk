// The --look-at shots and the screenshots: each shot's light and camera,
// saving its file, and the F12 screenshot of the frame on screen.
#include <spdlog/spdlog.h>

#include <cstddef>
#include <filesystem>
#include <format>
#include <system_error>
#include <utility>

#include <cmath>

#include <glm/trigonometric.hpp>

#include "Game.hpp"
#include "Screenshot.hpp"

namespace mechapunk {

bool Game::StepLook() {
    constexpr int kSettleFrames = 30;
    if (lookIndex_ >= looks_.size() * 2) {
        return false;
    }
    const LookAt& look = looks_[lookIndex_ / 2];
    const bool toward = lookIndex_ % 2 == 0;
    dayMinuteOverride_ = look.minuteOfDay;
    overcastOverride_ = look.rain ? 1.0F : 0.0F;
    city_.showNavigation = look.navigation;
    glm::vec3 sun = CityView::TowardSun(look.minuteOfDay);
    sun.y = 0.0F;
    camera_.LookAlong(toward ? sun : -sun);
    if (!lookView_) {
        lookView_ = std::pair{camera_.Distance(), camera_.Pitch()};
        lookTarget_ = camera_.Target();
    }
    constexpr float kCloseDistance = 40.0F * CityView::kUnitsPerMeter;
    constexpr float kClosePitch = 15.0F;
    if (look.inside) {
        if (lookFrames_ == 0) {
            OpenBuilding(HabitatNear(city_, *lookTarget_));
        }
    } else {
        selection_ = {};
        if (lookFrames_ == 0 && lookTarget_) {
            camera_.FocusTarget(*lookTarget_);
        }
        camera_.Focus(camera_.Target(), look.close ? kCloseDistance : lookView_->first);
        camera_.SetPitch(look.close ? kClosePitch : lookView_->second);
    }
    if (cameraPose_) {
        const float yaw = glm::radians(cameraPose_->yaw);
        camera_.LookAlong({-std::sin(yaw), 0.0F, -std::cos(yaw)});
        camera_.FocusTarget({cameraPose_->x, 0.0F, cameraPose_->z});
        camera_.Focus(camera_.Target(), cameraPose_->distance);
        camera_.SetPitch(cameraPose_->pitch);
    }
    if (++lookFrames_ >= kSettleFrames) {
        lookFrames_ = 0;
        lookShot_ = true;
    }
    return true;
}

void Game::SaveLookShot() {
    const LookAt& look = looks_[lookIndex_ / 2];
    const auto minute = static_cast<int>(look.minuteOfDay);
    const std::filesystem::path path =
        std::format("screenshots/look-{:02}{:02}{}{}{}{}{}-{}.png", minute / 60, minute % 60,
                    look.rain ? "r" : "", look.close ? "c" : "", look.inside ? "i" : "",
                    look.navigation ? "n" : "", cameraPose_ ? "p" : "",
                    lookIndex_ % 2 == 0 ? "toward" : "away");
    if (auto saved = SaveScreenshot(path, width_, height_); !saved) {
        spdlog::error("Screenshot failed: {}", saved.error());
    } else {
        const glm::vec3 eye = camera_.Position();
        const glm::vec3 aim = camera_.Target();
        spdlog::info(
            "Saved {}: camera at {:.1f}, {:.1f}, {:.1f} looking at "
            "{:.1f}, {:.1f}, {:.1f}",
            path.string(), eye.x, eye.y, eye.z, aim.x, aim.y, aim.z);
    }
    ++lookIndex_;
}

void Game::TakeScreenshot() {
    auto path = TimestampedScreenshotPath("screenshots");
    if (!path) {
        ShowMessage(std::format("Screenshot failed: {}", path.error()));
        return;
    }
    auto saved = SaveScreenshot(*path, width_, height_);
    ShowMessage(saved
                    ? std::format("Screenshot saved: {}", path->string())
                    : std::format("Screenshot failed: {}", saved.error()));
}

}  // namespace mechapunk
