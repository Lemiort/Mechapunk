// REQ-287
// Makes the facade tiles in assets/textures/facades from the game's own
// buildings (specs/005-building-lod/contracts/facade-tiles.md "The tool"):
//   mechapunk-facade-bake --out FOLDER    makes all pictures and the catalogue
//   mechapunk-facade-bake --check         names the outdated tiles

#include <glad/gl.h>

#include <GLFW/glfw3.h>
#include <miniz.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "BootAssets.hpp"
#include "FacadeExamples.hpp"
#include "GraphicsSettings.hpp"
#include "Photograph.hpp"
#include "Platform.hpp"

namespace {

using namespace mechapunk;
namespace fs = std::filesystem;

template <typename T>
T OrThrow(std::expected<T, std::string> result) {
    if (!result) {
        throw std::runtime_error(result.error());
    }
    return std::move(*result);
}

int Check() {
    const auto file = fs::path("textures") / "facades" / "facades.json";
    const TileCatalogue catalogue = OrThrow(ReadTileCatalogue(file));
    int outdated = 0;
    const auto examples = TileExamples();
    for (const auto& [kind, example] : examples) {
        const auto tile = catalogue.Find(kind);
        if (!tile || catalogue.tiles[*tile].fingerprint != OrThrow(FingerprintOf(example, "."))) {
            std::println("{}: {}", tile ? "outdated" : "missing", NameOf(kind));
            ++outdated;
        }
    }
    std::println("{} of {} tiles are outdated or missing", outdated, examples.size());
    return outdated == 0 ? 0 : 1;
}

// Rows from the bottom.
void WritePng(const fs::path& file, const std::vector<std::uint8_t>& pixels, int width, int height, int channels) {
    std::size_t size = 0;
    void* png = tdefl_write_image_to_png_file_in_memory_ex(pixels.data(), width, height, channels, &size, MZ_BEST_COMPRESSION, MZ_TRUE);
    if (png == nullptr) {
        throw std::runtime_error("cannot make " + file.string());
    }
    std::ofstream out(file, std::ios::binary);
    out.write(static_cast<const char*>(png), static_cast<std::streamsize>(size));
    mz_free(png);
    if (!out) {
        throw std::runtime_error("cannot write " + file.string());
    }
}

void Bake(const fs::path& out) {
    BootAssets assets;
    {
        AsyncAssetLoader loader;
        EnqueueBootAssets(loader, assets);
        for (;;) {
            loader.Poll(100);
            const auto status = loader.GetStatus();
            if (status.done >= status.total) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
    GameRenderer renderer(1600, 900, &assets);
    for (const auto& step : renderer.GlSteps()) {
        step.run();
    }
    renderer.Resize(1600, 900);
    RenderSettings settings = GameDefaultRenderSettings();
    renderer.SetRenderSettings(settings);
    renderer.SetWetness(0.0F);
    const sim::City nowhere;
    CityView view(nowhere, 1, renderer.Assets(), &assets);
    const bake::MarkedPanes marked(renderer.Assets());

    const auto examples = TileExamples();
    const int rows = (static_cast<int>(examples.size()) + kTilesAcross - 1) / kTilesAcross;
    const int width = kTilesAcross * kTileTexels;
    const int height = rows * kTileTexels;
    const auto texels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    std::vector<std::uint8_t> base(texels * 3);
    std::vector<std::uint8_t> surface(texels * 4);
    std::vector<std::uint8_t> panes(texels * 8);
    TileCatalogue catalogue;
    for (const auto& [kind, example] : examples) {
        const bake::TilePictures pictures = bake::Photograph(renderer, view, example);
        const int index = static_cast<int>(catalogue.tiles.size());
        const Tile tile{.kind = kind,
                        .x = (index % kTilesAcross) * kTileTexels,
                        .y = (index / kTilesAcross) * kTileTexels,
                        .cellsAcross = example.patch.cells,
                        .cellsUp = example.patch.rows,
                        .fingerprint = OrThrow(FingerprintOf(example, "."))};
        for (int row = 0; row < kTileTexels; ++row) {
            const auto copy = [&](std::vector<std::uint8_t>& to, const std::vector<std::uint8_t>& from, std::size_t bytes) {
                std::memcpy(&to[((static_cast<std::size_t>(tile.y + row) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(tile.x)) * bytes],
                            &from[static_cast<std::size_t>(row) * kTileTexels * bytes], kTileTexels * bytes);
            };
            copy(base, pictures.base, 3);
            copy(surface, pictures.surface, 4);
            copy(panes, pictures.panes, 8);
        }
        std::println("{:2} {}: {} x {} cells, {:.0f}% glass", index, NameOf(kind), example.patch.cells, example.patch.rows, pictures.glassShare * 100.0F);
        catalogue.tiles.push_back(tile);
    }
    fs::create_directories(out);
    WritePng(out / "facades_base.png", base, width, height, 3);
    WritePng(out / "facades_surface.png", surface, width, height, 4);
    WritePng(out / "facades_panes.png", panes, width * 2, height, 4);
    if (const auto written = WriteTileCatalogue(catalogue, out / "facades.json"); !written) {
        throw std::runtime_error(written.error());
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const std::vector<std::string_view> arguments(argv + 1, argv + argc);
        const bool check = arguments.size() == 1 && arguments[0] == "--check";
        if (!check && (arguments.size() != 2 || arguments[0] != "--out")) {
            std::println(stderr, "usage: mechapunk-facade-bake --out FOLDER | --check");
            return 2;
        }
        const fs::path out = check ? fs::path() : fs::absolute(arguments[1]);
        fs::current_path(ExeFolder());
        if (check) {
            return Check();
        }
        if (glfwInit() == 0) {
            throw std::runtime_error("cannot start GLFW");
        }
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        GLFWwindow* window = glfwCreateWindow(1600, 900, "facade bake", nullptr, nullptr);
        if (window == nullptr) {
            glfwTerminate();
            throw std::runtime_error("cannot create an OpenGL 4.6 window");
        }
        glfwMakeContextCurrent(window);
        int status = 0;
        try {
            if (gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)) == 0) {
                throw std::runtime_error("cannot load OpenGL");
            }
            Bake(out);
        } catch (const std::exception& error) {
            std::println(stderr, "{}", error.what());
            status = 1;
        }
        glfwDestroyWindow(window);
        glfwTerminate();
        return status;
    } catch (const std::exception& error) {
        std::println(stderr, "{}", error.what());
        return 1;
    }
}
