// Mechapunk: observe a simulated cyberpunk city. The simulation runs on its
// own thread; this file opens the window and starts the game. The Game class
// lives in Game.hpp; its bodies are split by topic into GameWindow.cpp,
// GameSelection.cpp, GamePanels.cpp and GameLookAt.cpp.
#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <cstddef>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <span>

#include "Game.hpp"
#include "MainMenu.hpp"
#include "Platform.hpp"
#include "Startup.hpp"

namespace {

using namespace mechapunk;

int RunGame(GLFWwindow& window, const Options& options) {
    Game game(window, options, LoadWorldOnScreen(window, options));
    return game.Run();
}

}  // namespace

int main(int argc, char* argv[]) {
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
    // log says so, and Game::Key says the same for an Esc that closes.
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
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);

    int result = EXIT_FAILURE;
    try {
        if (argc == 1) {
            // A bare launch gets the main menu (task AJ3); any argument
            // keeps the boot as it was, so scripts and tools/drive-game.ps1
            // work unchanged.
            MenuChoice choice;
            {
                MainMenu menu(*window, *options);
                choice = menu.Run();
            }  // The menu's overlay is gone before the boot makes its own.
            if (choice.proceed) {
                if (choice.startNew) {
                    options->startNew = true;
                }
                result = RunGame(*window, *options);
            } else {
                result = EXIT_SUCCESS;
            }
        } else {
            result = RunGame(*window, *options);
        }
    } catch (const std::exception& error) {
        spdlog::critical("Mechapunk failed: {}", error.what());
    }
    // GL resources are released inside RunGame while the context is alive.
    glfwDestroyWindow(window);
    glfwTerminate();
    // Decision 14: the updater applies the staged update at a clean exit -
    // after the window is gone and every file of the install has closed. A
    // crash skips this and the marker stands for the next clean exit.
    SpawnUpdaterIfStaged();
    return result;
}
