// The game's window and input: the run loop, GLFW's callbacks, the keys and
// the held keys and mouse, the status messages, and logging a failed
// simulation.
#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <format>
#include <system_error>
#include <utility>

#include "Game.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

// The boot finished the renderer under the loading screen (task AH6) and
// decoded the assets beside the world worker (task AH3): the constructor
// moves both in and makes the city, the camera and the rain from them,
// behind the screen's last "Preparing the game ..." frame. The city view
// takes the store's address for its kit, part and train meshes; the
// massing stays on this thread, as the design's out-of-scope says.
Game::Game(GLFWwindow& window, const Options& options, BootResult boot,
           GraphicsSettings& graphicsSettings)
    : window_(window),
      savePath_(options.savePath),
      assets_(std::move(boot.assets)),
      renderer_(std::move(boot.renderer)),
      host_(std::move(boot.world)),
      city_(host_.City(), host_.Seed(), renderer_.Assets(), &assets_),
      camera_(city_.Center(), city_.Extent() * 1.1F),
      rain_(renderer_.MakeRain(CityView::kUnitsPerMeter)),
      lastFrameAt_(glfwGetTime()),
      looks_(options.lookAt),
      cameraPose_(options.cameraPose),
      graphicsSettings_(graphicsSettings) {
    city_.AddLights(scene_);
    if (!looks_.empty()) {
        // Low, to show the sky over the whole city.
        camera_.SetPitch(OrbitCamera::kMinPitch);
        // The shots compare like with like: freeze the world so every run
        // settles on the same city, whatever the frame pace.
        host_.SetPaused(true);
    }
    if (options.follow != 0) {
        selection_.robot = sim::EntityId{options.follow};
        following_ = true;
        jumpTo_ = selection_.robot;
    }
    glfwSetWindowUserPointer(&window_, this);
    glfwSetKeyCallback(&window_, &Game::OnKey);
    glfwSetScrollCallback(&window_, &Game::OnScroll);
    glfwSetFramebufferSizeCallback(&window_, &Game::OnResize);
    glfwGetFramebufferSize(&window_, &width_, &height_);
    renderer_.Resize(width_, height_);
    // The player's graphics settings over the boot's, once at start; the
    // window previews its draft the same way. REQ-265
    renderer_.SetRenderSettings(graphicsSettings_.Committed());
    // After the game's own callbacks: ImGui forwards events to them. The ini
    // lives under the user data directory (task AJ), not the working
    // directory.
    overlay_ = std::make_unique<ImGuiOverlay>(
        window_, ImGuiOverlaySettings{.iniFile = UserDataFile("mechapunk-ui.ini")});
    theme::Apply();
}

Game::~Game() {
    // Restores the game's callbacks while the GL context is current.
    overlay_.reset();
    glfwSetWindowUserPointer(&window_, nullptr);
}

int Game::Run() {
    auto last = std::chrono::steady_clock::now();
    while (glfwWindowShouldClose(&window_) == 0) {
        const auto now = std::chrono::steady_clock::now();
        const auto seconds =
            std::chrono::duration<float>(now - last).count();
        last = now;
        if (const auto failure = host_.Failure()) {
            LogFailure(failure);
            return EXIT_FAILURE;
        }
        HandleHeldInput(seconds);
        if (!looks_.empty() && !StepLook()) {
            break;
        }
        if (width_ > 0 && height_ > 0) {
            RenderFrame();
            if (lookShot_) {
                lookShot_ = false;
                SaveLookShot();
            }
            if (screenshotRequested_) {
                // Read the finished frame before it is swapped away.
                screenshotRequested_ = false;
                TakeScreenshot();
            }
            glfwSwapBuffers(&window_);
        }
        glfwPollEvents();
    }
    host_.Stop();
    if (auto saved = host_.Save(savePath_); !saved) {
        spdlog::error("Saving on exit failed: {}", saved.error());
        return EXIT_FAILURE;
    }
    spdlog::info("Saved {}", savePath_.string());
    return EXIT_SUCCESS;
}

// The graphics settings window, drawn from the frame loop while it is
// open: the draft previews through the renderer as it changes, Save keeps
// it, and Cancel or the title bar's close brings the committed look back.
// REQ-265 REQ-267
void Game::DrawGraphicsSettings() {
    if (!graphicsSettingsOpen_) {
        return;
    }
    bool stays = true;
    SettingsScreenResult result;
    if (theme::BeginPanel("Graphics Settings", &stays,
                          ImGuiWindowFlags_AlwaysAutoResize)) {
        result = graphicsSettings_.DrawBody();
    }
    theme::EndPanel();
    if (result.action == SettingsAction::Save) {
        CloseGraphicsSettings();
    } else if (result.action == SettingsAction::Cancel || !stays) {
        graphicsSettings_.Cancel();
        CloseGraphicsSettings();
    } else if (result.changed) {
        renderer_.SetRenderSettings(graphicsSettings_.Draft());
    }
}

void Game::ToggleGraphicsSettings() {
    if (graphicsSettingsOpen_) {
        graphicsSettings_.Cancel();
        CloseGraphicsSettings();
    } else {
        graphicsSettings_.Open();
        graphicsSettingsOpen_ = true;
    }
}

void Game::CloseGraphicsSettings() {
    renderer_.SetRenderSettings(graphicsSettings_.Committed());
    graphicsSettingsOpen_ = false;
}

Game* Game::From(GLFWwindow* window) {
    return static_cast<Game*>(glfwGetWindowUserPointer(window));
}

void Game::OnKey(GLFWwindow* window, int key, int /*scancode*/, int action,
                 int /*mods*/) {
    if (Game* game = From(window); game != nullptr) {
        game->Key(key, action);
    }
}

void Game::OnScroll(GLFWwindow* window, double /*x*/, double y) {
    if (Game* game = From(window);
        game != nullptr && !game->overlay_->WantsMouse()) {
        game->camera_.Zoom(static_cast<float>(y));
    }
}

void Game::OnResize(GLFWwindow* window, int width, int height) {
    if (Game* game = From(window); game != nullptr) {
        game->width_ = width;
        game->height_ = height;
        game->renderer_.Resize(width, height);
    }
}

void Game::Key(int key, int action) {
    if (action == GLFW_RELEASE || overlay_->WantsKeyboard()) {
        return;
    }
    if (key == GLFW_KEY_N) {
        host_.RequestStep();  // Repeats while held.
    }
    if (action != GLFW_PRESS) {
        return;
    }
    if (key == GLFW_KEY_ESCAPE) {
        // Step back out of the selection before quitting.
        if (selection_.robot.IsValid() || selection_.room.IsValid()) {
            selection_.robot = {};
            selection_.room = {};
        } else if (selection_.building.IsValid()) {
            selection_ = {};
        } else {
            // Decision 15's diagnostic: an Esc that closes says so in the
            // log, like the window's close callback does for the system.
            spdlog::info("Window close requested (Esc).");
            glfwSetWindowShouldClose(&window_, GLFW_TRUE);
        }
    } else if (key == GLFW_KEY_E || key == GLFW_KEY_PAGE_UP) {
        ChangeFloor(1);
    } else if (key == GLFW_KEY_Q || key == GLFW_KEY_PAGE_DOWN) {
        ChangeFloor(-1);
    } else if (key == GLFW_KEY_SPACE) {
        host_.SetPaused(!host_.IsPaused());
    } else if (key >= GLFW_KEY_1 &&
               key < GLFW_KEY_1 + static_cast<int>(kSpeeds.size())) {
        host_.SetSpeed(
            kSpeeds.at(static_cast<std::size_t>(key - GLFW_KEY_1)));
    } else if (key == GLFW_KEY_F) {
        following_ = !following_ && selection_.robot.IsValid();
    } else if (key == GLFW_KEY_T) {
        statistics_.open = !statistics_.open;
    } else if (key == GLFW_KEY_F12) {
        screenshotRequested_ = true;
    } else if (key == GLFW_KEY_F2) {
        // Toggles the graphics settings window; F2 is free (R10). REQ-265
        ToggleGraphicsSettings();
    } else if (key == GLFW_KEY_F5) {
        auto saved = host_.Save(savePath_);
        ShowMessage(saved ? std::format("Saved {}", savePath_.string())
                          : std::format("Save failed: {}", saved.error()));
    }
}

void Game::HandleHeldInput(float seconds) {
    const bool uiKeyboard = overlay_->WantsKeyboard();
    const auto held = [&](int key) {
        return !uiKeyboard && glfwGetKey(&window_, key) == GLFW_PRESS;
    };
    const float step = kPanPerSecond * seconds;
    float right = 0.0F;
    float forward = 0.0F;
    if (held(GLFW_KEY_W) || held(GLFW_KEY_UP)) {
        forward += step;
    }
    if (held(GLFW_KEY_S) || held(GLFW_KEY_DOWN)) {
        forward -= step;
    }
    if (held(GLFW_KEY_D) || held(GLFW_KEY_RIGHT)) {
        right += step;
    }
    if (held(GLFW_KEY_A) || held(GLFW_KEY_LEFT)) {
        right -= step;
    }
    if (right != 0.0F || forward != 0.0F) {
        camera_.Pan(right, forward);
        following_ = false;  // Moving the camera away stops following.
        trainFollowed_.reset();
    }

    double x = 0.0;
    double y = 0.0;
    glfwGetCursorPos(&window_, &x, &y);
    const bool buttonDown =
        glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_LEFT) ==
            GLFW_PRESS ||
        glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    // A press that starts over a window belongs to the UI until release.
    if (buttonDown && !wasDragging_) {
        pressOnUi_ = overlay_->WantsMouse();
    }
    const bool dragging = buttonDown && !pressOnUi_;
    if (dragging && wasDragging_) {
        camera_.Orbit(
            static_cast<float>(-(x - lastCursorX_) * kOrbitDegreesPerPixel),
            static_cast<float>((y - lastCursorY_) * kOrbitDegreesPerPixel));
    }
    // A left press and release with little movement is a click, not a
    // drag.
    const bool leftDown =
        glfwGetMouseButton(&window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    if (leftDown && !leftWasDown_) {
        clickTravel_ = 0.0;
    } else if (leftDown) {
        clickTravel_ +=
            std::abs(x - lastCursorX_) + std::abs(y - lastCursorY_);
    } else if (leftWasDown_ && clickTravel_ < kClickTolerance &&
               !pressOnUi_) {
        Click(x, y);
    }
    leftWasDown_ = leftDown;
    wasDragging_ = buttonDown;
    lastCursorX_ = x;
    lastCursorY_ = y;
}

void Game::ShowMessage(std::string message) {
    spdlog::info("{}", message);
    message_ = std::move(message);
    messageUntil_ = glfwGetTime() + kMessageSeconds;
}

void Game::LogFailure(const std::exception_ptr& failure) {
    try {
        std::rethrow_exception(failure);
    } catch (const std::exception& error) {
        spdlog::critical("Simulation failed: {}", error.what());
    } catch (...) {
        spdlog::critical("Simulation failed with an unknown error");
    }
}

}  // namespace mechapunk
