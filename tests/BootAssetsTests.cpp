// The boot's files (BootAssets.hpp), loaded by the real loader without a graphics
// card: from the folder
// the game runs in, and from folders with some or all missing.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>

#include "AsyncAssetLoader.hpp"
#include "BootAssets.hpp"
#include "RobotStore.hpp"
#include "SignAds.hpp"

namespace fs = std::filesystem;
using mechapunk::BootAssets;

namespace {

// The boot names its files relative to the working directory.
class WorkingIn {
public:
    explicit WorkingIn(const fs::path& folder) : before_(fs::current_path()) { fs::current_path(folder); }
    ~WorkingIn() { fs::current_path(before_); }
    WorkingIn(const WorkingIn&) = delete;
    WorkingIn& operator=(const WorkingIn&) = delete;

private:
    fs::path before_;
};

fs::path EmptyFolder(const std::string& name) {
    const fs::path folder = fs::temp_directory_path() / ("mechapunk-boot-" + name);
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

void LoadAll(AsyncAssetLoader& loader) {
    while (loader.GetStatus().done != loader.GetStatus().total) {
        loader.Poll(32);
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
}

}  // namespace

// Every file is only queued by the call - the world loads meanwhile - and
// lands from Poll in its place.
// REQ-219
TEST(BootAssets, TheGamesFilesAllLoadThroughTheLoader) {
    const WorkingIn assetsFolder{MECHAPUNK_RUNTIME_DIR};
    BootAssets assets;
    AsyncAssetLoader loader;
    mechapunk::EnqueueBootAssets(loader, assets);
    EXPECT_LE(AsyncAssetLoader::kMaxPoolSize, 4U);
    EXPECT_GT(loader.GetStatus().total, 49U);
    EXPECT_EQ(loader.GetStatus().done, 0U);
    EXPECT_TRUE(assets.surfaces.empty());
    EXPECT_TRUE(assets.models.empty());

    LoadAll(loader);
    for (const mechapunk::BootFailure& failure : assets.failures) {
        ADD_FAILURE() << failure.path << ": " << failure.reason;
    }
    EXPECT_NO_THROW(assets.RequireAll());
    EXPECT_EQ(assets.surfaces.size(), mechapunk::kSurfaceTextures.size());
    EXPECT_TRUE(assets.flatNormal.has_value());
    ASSERT_EQ(assets.patterns.size(), mechapunk::kPatternStems.size());
    for (const auto& [stem, maps] : assets.patterns) {
        EXPECT_TRUE(maps.base && maps.normal && maps.arm) << stem;
    }
    EXPECT_EQ(assets.posters.size(), static_cast<std::size_t>(mechapunk::kSignAds));
    EXPECT_TRUE(assets.interiors.has_value());
    EXPECT_TRUE(assets.facades.base && assets.facades.surface && assets.facades.panes);
    for (const char* model : mechapunk::kPrimitiveModels) {
        EXPECT_TRUE(assets.models.contains(model)) << model;
    }
    EXPECT_GT(assets.models.size(), 20U);
    EXPECT_NE(assets.robots, nullptr);
}

// REQ-220
TEST(BootAssets, AMissingRequiredFileEndsTheBoot) {
    const fs::path folder = EmptyFolder("required");
    {
        const WorkingIn empty{folder};
        BootAssets assets;
        AsyncAssetLoader loader;
        mechapunk::EnqueueBootAssets(loader, assets);
        LoadAll(loader);
        const auto required = [&](const std::string& path) {
            return std::ranges::any_of(assets.failures, [&](const mechapunk::BootFailure& failure) {
                return failure.path == path && failure.required && !failure.reason.empty();
            });
        };
        for (const char* path : mechapunk::kSurfaceTextures) {
            EXPECT_TRUE(required(path)) << path;
        }
        EXPECT_TRUE(required(mechapunk::kFlatNormal));
        for (const char* path : mechapunk::kPrimitiveModels) {
            EXPECT_TRUE(required(path)) << path;
        }
        // Nothing else ends it: 7 surfaces, the flat normal and 3 models.
        EXPECT_EQ(std::ranges::count(assets.failures, true, &mechapunk::BootFailure::required), 11);
        const mechapunk::BootFailure* first = assets.FirstRequiredFailure();
        ASSERT_NE(first, nullptr);
        try {
            assets.RequireAll();
            FAIL() << "the boot went on";
        } catch (const std::runtime_error& error) {
            EXPECT_TRUE(std::string{error.what()}.starts_with(first->path)) << error.what();
        }
    }
    fs::remove_all(folder);
}

// Each missing optional file is noted by itself; the rest of its set still
// loads.
// REQ-221
TEST(BootAssets, AMissingOptionalFileOnlyLeavesItsOwnPlaceEmpty) {
    const fs::path folder = EmptyFolder("optional");
    const fs::path source{MECHAPUNK_RUNTIME_DIR};
    fs::copy(source / "textures", folder / "textures", fs::copy_options::recursive);
    fs::create_directories(folder / "models");
    for (const char* model : mechapunk::kPrimitiveModels) {
        fs::copy_file(source / model, folder / model);
    }
    const std::string missing = "textures/pbr/brick_nor_gl.jpg";
    const std::string poster = std::string{mechapunk::kPosterDirectory} + mechapunk::SignAdName(3);
    ASSERT_TRUE(fs::remove(folder / missing));
    ASSERT_TRUE(fs::remove(folder / poster));
    {
        const WorkingIn partial{folder};
        BootAssets assets;
        AsyncAssetLoader loader;
        mechapunk::EnqueueBootAssets(loader, assets);
        LoadAll(loader);
        EXPECT_NO_THROW(assets.RequireAll());
        for (const std::string& path : {missing, poster}) {
            EXPECT_EQ(std::ranges::count(assets.failures, path, &mechapunk::BootFailure::path), 1) << path;
        }
        EXPECT_FALSE(assets.patterns.at("brick").normal.has_value());
        EXPECT_TRUE(assets.patterns.at("brick").base.has_value());
        EXPECT_TRUE(assets.patterns.at("concrete").normal.has_value());
        EXPECT_FALSE(assets.posters.contains(3));
        EXPECT_EQ(assets.posters.size(), static_cast<std::size_t>(mechapunk::kSignAds) - 1);
        // No city models, no robots: the boot goes on without them.
        EXPECT_EQ(assets.models.size(), mechapunk::kPrimitiveModels.size());
        EXPECT_EQ(assets.robots, nullptr);
    }
    fs::remove_all(folder);
}
