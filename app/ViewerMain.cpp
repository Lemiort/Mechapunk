// REQ-260: the viewer's start.

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <print>
#include <string_view>
#include <vector>

#include "BuildingLab.hpp"
#include "Platform.hpp"
#include "ViewerOptions.hpp"

int main(int argc, char** argv) {
    using namespace mechapunk;
    const auto started = std::chrono::steady_clock::now();
    const std::vector<std::string_view> arguments(argv + 1, argv + argc);
    std::optional<ViewerOptions> options = ParseViewerOptions(arguments);
    if (!options) {
        std::println(stderr, "{}", kViewerUsage);
        return 2;
    }
    // A path given counts from where the program was called; the game's files
    // are beside the program when they are not there.
    if (!options->pictures.empty()) {
        options->pictures = std::filesystem::absolute(options->pictures);
    }
    if (!std::filesystem::exists("shaders")) {
        std::filesystem::current_path(ExeFolder());
    }
    if (glfwInit() == 0) {
        return EXIT_FAILURE;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (!options->pictures.empty()) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    }
    GLFWwindow* window = glfwCreateWindow(kViewerWidth, kViewerHeight, "Mechapunk objects", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(options->pictures.empty() ? 1 : 0);
    if (gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)) == 0 || !GLAD_GL_VERSION_4_6) {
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
        result = RunViewer(*window, *options, started);
    } catch (const std::exception& error) {
        spdlog::critical("The viewer failed: {}", error.what());
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}
