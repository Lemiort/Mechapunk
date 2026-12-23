// Mechapunk: observe a simulated cyberpunk city. The simulation runs on its
// own thread; this file opens the window and starts the game. The Game class
// lives in Game.hpp; its bodies are split by topic into GameWindow.cpp,
// GameSelection.cpp, GamePanels.cpp, GamePause.cpp and GameLookAt.cpp.
#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <cstddef>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

#include "Game.hpp"
#include "GraphicsSettings.hpp"
#include "MainMenu.hpp"
#include "Platform.hpp"
#include "Startup.hpp"

namespace {

using namespace mechapunk;

// The log's shape: each file rolls at 2 MB and three rotated files stay
// beside it, so the trace of a failed session survives the next launches and
// the folder stays bounded.
constexpr std::size_t kLogMaxFileSize = 2 * 1024 * 1024;
constexpr std::size_t kLogRotatedFiles = 3;

// The log's two lines: the console as before, and a rotating file under the
// user's data directory (UserData.hpp's LogFilePath). A console-only log is
// a black box after the fact - the window's stderr dies with it, and the
// updater exe is silent by design (decision 14) - so the update's spawn and
// the game's own errors leave a trace beside the save. A log the machine
// refuses must not keep the game from running: spdlog's console logger stays
// and the failure says so there.
void SetupLogging() {
    try {
        auto console = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
        auto file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            LogFilePath().string(), kLogMaxFileSize, kLogRotatedFiles);
        auto logger = std::make_shared<spdlog::logger>(
            "mechapunk", spdlog::sinks_init_list{console, file});
        // Flush at info: the update's lines are info, and a kill right after
        // them must not lose the trace.
        logger->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(logger));
        spdlog::info("Logging to '{}'", LogFilePath().string());
    } catch (const spdlog::spdlog_ex& error) {
        spdlog::warn("Unable to open the log file: {}", error.what());
    }
}

// The GL state the menu and the game's renderer start from. The engine
// leaves its own behind, so a second city must not begin on what the first
// one ended with.
// REQ-269
void ResetGlState() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_RASTERIZER_DISCARD);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
}

GameOutcome RunGame(GLFWwindow& window, const Options& options,
                    GraphicsSettings& graphicsSettings) {
    ResetGlState();
    // REQ-197
    Game game(window, options, LoadWorldOnScreen(window, options),
              graphicsSettings);
    return game.Run();
}

// The run: the menu, the city chosen there, and the menu again whenever the
// player leaves a city for it, until they leave for the desktop or something
// fails. A bare launch gets the main menu first (task AJ3); any argument
// keeps the boot as it was, so scripts and tools/drive-game.ps1 work
// unchanged, and such a run makes the menu only when it is first asked for.
// REQ-269
int RunSessions(GLFWwindow& window, const Options& launch, bool menuFirst) {
    // The run's one copy of the player's graphics settings, lent to the menu
    // and the games. A missing file means the shipped defaults, and so does
    // a malformed one, which the engine logs.
    // REQ-264 REQ-267
    GraphicsSettings graphicsSettings(LoadGraphicsSettings());
    std::optional<MainMenu> menu;
    Options session = launch;
    bool atMenu = menuFirst;
    while (true) {
        if (atMenu) {
            ResetGlState();
            if (!menu) {
                menu.emplace(window, launch, graphicsSettings);
            }
            const MenuChoice choice = menu->Run();
            if (!choice.proceed) {
                return EXIT_SUCCESS;
            }
            session = SessionOptions(launch, choice);
        }
        switch (RunGame(window, session, graphicsSettings)) {
            case GameOutcome::MainMenu:
                atMenu = true;
                break;
            case GameOutcome::Desktop:
                return EXIT_SUCCESS;
            case GameOutcome::Failure:
                return EXIT_FAILURE;
        }
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    // The log stands up first: every failure below - the options parsing
    // included - leaves its trace in the user's data directory.
    SetupLogging();
    // The bat is gone (decision 14): a double-click must still find the
    // game's assets, so when the working directory holds none the game runs
    // from its own exe's folder instead. Scripts pass a working directory
    // that holds them and keep their behaviour, --save included.
    if (!std::filesystem::exists("shaders")) {
        std::filesystem::current_path(ExeFolder());
    }
    auto options =
        ParseOptions(std::span(argv, static_cast<std::size_t>(argc)));
    if (!options) {
        return EXIT_FAILURE;
    }
    if (glfwInit() == 0) {
        return EXIT_FAILURE;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(kWindowWidth, kWindowHeight,
                                          "Mechapunk", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    // The game died on its own twice and the log said nothing: when the
    // window's close is requested (the X button, Alt+F4, the system) the
    // log says so, and Game::SaveToLeave says the same for the pause
    // menu's exit.
    glfwSetWindowCloseCallback(window, [](GLFWwindow*) {
        spdlog::info("Window close requested (system close).");
    });
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)) == 0 ||
        !GLAD_GL_VERSION_4_6) {
        spdlog::critical("OpenGL 4.6 core is required");
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    int result = EXIT_FAILURE;
    try {
        result = RunSessions(*window, *options, argc == 1);
    } catch (const std::exception& error) {
        spdlog::critical("Mechapunk failed: {}", error.what());
    }
    // GL resources are released inside RunSessions while the context is
    // alive, and so are the menu's update workers, before the updater below
    // looks for a staged update.
    glfwDestroyWindow(window);
    glfwTerminate();
    // Decision 14: the updater applies the staged update at a clean exit -
    // after the window is gone and every file of the install has closed. A
    // crash skips this and the marker stands for the next clean exit.
    SpawnUpdaterIfStaged();
    return result;
}
