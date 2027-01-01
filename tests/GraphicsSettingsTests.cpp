// The graphics settings' pure parts (tasks G1, G3): the shipped collection,
// the clamps that bound every exposed control - the menu (REQ-265) edits
// within them, a loaded file passes through them once and the reset returns
// to them - the draft that Save commits and Cancel drops (REQ-267), and the
// file round-trip through the engine's glaze I/O, the
// user data directory's base redirected to a temp path so no test touches
// the player's settings. The window's ImGui body is verified by build plus
// the user in the game (quickstart.md), not here.
// REQ-264 REQ-265

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include "GraphicsSettings.hpp"

using namespace mechapunk;

// REQ-264
TEST(GameDefaultRenderSettings, TheShippedCollection) {
    const RenderSettings settings = GameDefaultRenderSettings();
    // Reflections at the mirror-street testing's values; the roughness gate
    // keeps them to glass and polished metal. REQ-202
    EXPECT_TRUE(settings.reflections.enabled);
    EXPECT_EQ(settings.reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(settings.reflections.maxDistance, 1000.0F);
    EXPECT_FLOAT_EQ(settings.reflections.thickness, 0.05F);
    EXPECT_FLOAT_EQ(settings.reflections.stepScale, 12.0F);
    EXPECT_FLOAT_EQ(settings.reflections.roughnessStart, 0.3F);
    EXPECT_FLOAT_EQ(settings.reflections.roughnessEnd, 0.45F);
    // Shadows at the boot's 4096 edge and 1024 point-light faces.
    EXPECT_EQ(settings.shadows.resolution, 4096);
    EXPECT_EQ(settings.shadows.pointResolution, 1024);
    // Bloom: the boot's strength, the engine's threshold and radius.
    EXPECT_FLOAT_EQ(settings.bloom.strength, 0.4F);
    EXPECT_FLOAT_EQ(settings.bloom.threshold, 1.0F);
    EXPECT_FLOAT_EQ(settings.bloom.radius, 1.0F);
    // Tone mapping: the boot's ACES at zero exposure.
    EXPECT_TRUE(settings.toneMapping.op == ToneMapOperator::Aces);
    EXPECT_FLOAT_EQ(settings.toneMapping.exposure, 0.0F);
}

// REQ-264
TEST(GraphicsSettingsClamps, TheSsrRanges) {
    // Reach: 10 .. 5000 metres - inside passes through, at both bounds,
    // below and above clamp.
    EXPECT_FLOAT_EQ(ClampReach(1000.0F), 1000.0F);
    EXPECT_FLOAT_EQ(ClampReach(10.0F), 10.0F);
    EXPECT_FLOAT_EQ(ClampReach(5000.0F), 5000.0F);
    EXPECT_FLOAT_EQ(ClampReach(1.0F), 10.0F);
    EXPECT_FLOAT_EQ(ClampReach(9000.0F), 5000.0F);
    // Step size: 1 .. 32 pixels.
    EXPECT_FLOAT_EQ(ClampStepScale(12.0F), 12.0F);
    EXPECT_FLOAT_EQ(ClampStepScale(1.0F), 1.0F);
    EXPECT_FLOAT_EQ(ClampStepScale(32.0F), 32.0F);
    EXPECT_FLOAT_EQ(ClampStepScale(0.0F), 1.0F);
    EXPECT_FLOAT_EQ(ClampStepScale(64.0F), 32.0F);
    // Step count: 8 .. 128, the engine's cap at the top.
    EXPECT_EQ(ClampStepCount(64), 64);
    EXPECT_EQ(ClampStepCount(8), 8);
    EXPECT_EQ(ClampStepCount(128), 128);
    EXPECT_EQ(ClampStepCount(1), 8);
    EXPECT_EQ(ClampStepCount(1000), 128);
}

// REQ-264
TEST(GraphicsSettingsClamps, TheBloomAndExposureRanges) {
    // Bloom strength: 0 .. 0.5.
    EXPECT_FLOAT_EQ(ClampBloomStrength(0.4F), 0.4F);
    EXPECT_FLOAT_EQ(ClampBloomStrength(0.0F), 0.0F);
    EXPECT_FLOAT_EQ(ClampBloomStrength(0.5F), 0.5F);
    EXPECT_FLOAT_EQ(ClampBloomStrength(-1.0F), 0.0F);
    EXPECT_FLOAT_EQ(ClampBloomStrength(2.0F), 0.5F);
    // Bloom threshold: 0 .. 4.
    EXPECT_FLOAT_EQ(ClampBloomThreshold(1.0F), 1.0F);
    EXPECT_FLOAT_EQ(ClampBloomThreshold(0.0F), 0.0F);
    EXPECT_FLOAT_EQ(ClampBloomThreshold(4.0F), 4.0F);
    EXPECT_FLOAT_EQ(ClampBloomThreshold(-0.5F), 0.0F);
    EXPECT_FLOAT_EQ(ClampBloomThreshold(9.0F), 4.0F);
    // Bloom radius: 0.5 .. 3 texels.
    EXPECT_FLOAT_EQ(ClampBloomRadius(1.0F), 1.0F);
    EXPECT_FLOAT_EQ(ClampBloomRadius(0.5F), 0.5F);
    EXPECT_FLOAT_EQ(ClampBloomRadius(3.0F), 3.0F);
    EXPECT_FLOAT_EQ(ClampBloomRadius(0.1F), 0.5F);
    EXPECT_FLOAT_EQ(ClampBloomRadius(10.0F), 3.0F);
    // Exposure: -4 .. +4 EV.
    EXPECT_FLOAT_EQ(ClampExposure(0.0F), 0.0F);
    EXPECT_FLOAT_EQ(ClampExposure(-4.0F), -4.0F);
    EXPECT_FLOAT_EQ(ClampExposure(4.0F), 4.0F);
    EXPECT_FLOAT_EQ(ClampExposure(-9.0F), -4.0F);
    EXPECT_FLOAT_EQ(ClampExposure(9.0F), 4.0F);
}

// REQ-264
TEST(GraphicsSettingsClamps, TheShadowResolutionSnapsToTheChoices) {
    // The combo's members pass through; anything between snaps to the
    // nearest one.
    EXPECT_EQ(ClampShadowResolution(512), 512);
    EXPECT_EQ(ClampShadowResolution(1024), 1024);
    EXPECT_EQ(ClampShadowResolution(2048), 2048);
    EXPECT_EQ(ClampShadowResolution(4096), 4096);
    EXPECT_EQ(ClampShadowResolution(0), 512);
    EXPECT_EQ(ClampShadowResolution(100000), 4096);
    EXPECT_EQ(ClampShadowResolution(700), 512);
    EXPECT_EQ(ClampShadowResolution(800), 1024);
}

// REQ-264
TEST(ClampRenderSettings, TheWholeCollectionClamped) {
    // A wild collection - every exposed row out of its range - clamps into
    // the bounds, and the point resolution follows the snapped resolution
    // as a quarter of it rather than keeping its wild value.
    RenderSettings wild;
    wild.shadows.resolution = 100;
    wild.shadows.pointResolution = 7;
    wild.reflections.maxDistance = 99999.0F;
    wild.reflections.stepScale = 0.0F;
    wild.reflections.maxSteps = 1000;
    wild.bloom.strength = 2.0F;
    wild.bloom.threshold = -1.0F;
    wild.bloom.radius = 10.0F;
    wild.toneMapping.exposure = 9.0F;
    const RenderSettings clamped = ClampRenderSettings(wild);
    EXPECT_EQ(clamped.shadows.resolution, 512);
    EXPECT_EQ(clamped.shadows.pointResolution, 128);
    EXPECT_FLOAT_EQ(clamped.reflections.maxDistance, 5000.0F);
    EXPECT_FLOAT_EQ(clamped.reflections.stepScale, 1.0F);
    EXPECT_EQ(clamped.reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(clamped.bloom.strength, 0.5F);
    EXPECT_FLOAT_EQ(clamped.bloom.threshold, 0.0F);
    EXPECT_FLOAT_EQ(clamped.bloom.radius, 3.0F);
    EXPECT_FLOAT_EQ(clamped.toneMapping.exposure, 4.0F);
    // The hidden thickness passes through untouched; an older file's roughness
    // gate, which made mirrors of paint and plastic, does not.
    EXPECT_FLOAT_EQ(clamped.reflections.thickness, wild.reflections.thickness);
    EXPECT_FLOAT_EQ(clamped.reflections.roughnessStart, 0.3F);
    EXPECT_FLOAT_EQ(clamped.reflections.roughnessEnd, 0.45F);
    // The shipped collection is inside every range already: clamping it is
    // a no-op.
    const RenderSettings defaults = GameDefaultRenderSettings();
    const RenderSettings again = ClampRenderSettings(defaults);
    EXPECT_EQ(again.shadows.resolution, 4096);
    EXPECT_EQ(again.shadows.pointResolution, 1024);
    EXPECT_FLOAT_EQ(again.reflections.maxDistance, 1000.0F);
    EXPECT_FLOAT_EQ(again.reflections.stepScale, 12.0F);
    EXPECT_EQ(again.reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(again.bloom.strength, 0.4F);
    EXPECT_FLOAT_EQ(again.toneMapping.exposure, 0.0F);
}

namespace {

// Redirects the user data directory's base - %LOCALAPPDATA% on Windows,
// $HOME elsewhere (UserData.hpp) - to a temp path for the test's duration,
// so the file round-trip runs through the real UserDataDirectory() wiring
// without touching the player's settings. Restores the base and removes
// the directory afterwards. The name keeps every test's directory unique:
// gtest_discover_tests runs each TEST as its own ctest entry, so two
// guarded tests can run at the same time under ctest -j.
class ScopedUserDataBase {
public:
    explicit ScopedUserDataBase(std::string name) {
        dir_ = std::filesystem::temp_directory_path() /
               ("mechapunk-graphics-settings-tests-" + name);
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
        if (const char* stood = std::getenv(key_)) {
            stoodBase_ = true;
            oldBase_ = stood;
        }
        Apply(dir_.string());
    }

    ~ScopedUserDataBase() {
        Apply(stoodBase_ ? oldBase_ : std::string());
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    ScopedUserDataBase(const ScopedUserDataBase&) = delete;
    ScopedUserDataBase& operator=(const ScopedUserDataBase&) = delete;

private:
    static void Apply(const std::string& value) {
#ifdef _WIN32
        _putenv_s(key_, value.c_str());
#else
        if (value.empty()) {
            ::unsetenv(key_);
        } else {
            ::setenv(key_, value.c_str(), 1);
        }
#endif
    }

    std::filesystem::path dir_;
#ifdef _WIN32
    static constexpr const char* key_ = "LOCALAPPDATA";
#else
    static constexpr const char* key_ = "HOME";
#endif
    std::string oldBase_;
    bool stoodBase_ = false;
};

}  // namespace

// REQ-264
TEST(GraphicsSettingsFile, TheRoundTripPreservesEveryExposedValue) {
    // Entity 1's exposed rows, every one off its shipped default: the file
    // carries them back unchanged through the engine's glaze I/O.
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "mechapunk-graphics-settings-roundtrip.json";
    std::filesystem::remove(path);
    RenderSettings edited = GameDefaultRenderSettings();
    edited.reflections.enabled = false;
    edited.reflections.maxDistance = 2345.0F;
    edited.reflections.stepScale = 20.0F;
    edited.reflections.maxSteps = 64;
    edited.shadows.resolution = 2048;
    edited.shadows.pointResolution = 512;
    edited.bloom.strength = 0.25F;
    edited.bloom.threshold = 2.5F;
    edited.bloom.radius = 1.75F;
    edited.toneMapping.op = ToneMapOperator::Reinhard;
    edited.toneMapping.exposure = -1.5F;
    ASSERT_TRUE(SaveRenderSettings(edited, path));
    const std::optional<RenderSettings> loaded =
        LoadRenderSettings(path, GameDefaultRenderSettings());
    ASSERT_TRUE(loaded.has_value());
    EXPECT_FALSE(loaded->reflections.enabled);
    EXPECT_FLOAT_EQ(loaded->reflections.maxDistance, 2345.0F);
    EXPECT_FLOAT_EQ(loaded->reflections.stepScale, 20.0F);
    EXPECT_EQ(loaded->reflections.maxSteps, 64);
    EXPECT_EQ(loaded->shadows.resolution, 2048);
    EXPECT_EQ(loaded->shadows.pointResolution, 512);
    EXPECT_FLOAT_EQ(loaded->bloom.strength, 0.25F);
    EXPECT_FLOAT_EQ(loaded->bloom.threshold, 2.5F);
    EXPECT_FLOAT_EQ(loaded->bloom.radius, 1.75F);
    EXPECT_TRUE(loaded->toneMapping.op == ToneMapOperator::Reinhard);
    EXPECT_FLOAT_EQ(loaded->toneMapping.exposure, -1.5F);
    std::filesystem::remove(path);
}

// REQ-264
TEST(GraphicsSettingsFile, APartialFileKeepsTheDefaultsForMissingKeys) {
    // A few keys on paper, nothing else: glaze fills the rest from the
    // defaults the caller passes - here the shipped collection, so a
    // partial file never resets a row to an engine default.
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "mechapunk-graphics-settings-partial.json";
    std::filesystem::remove(path);
    {
        std::ofstream file(path);
        file << R"JSON({
  "reflections": { "maxDistance": 250.0 },
  "bloom": { "strength": 0.1 },
  "toneMapping": { "op": "None", "exposure": 2.0 }
}
)JSON";
    }
    const std::optional<RenderSettings> loaded =
        LoadRenderSettings(path, GameDefaultRenderSettings());
    ASSERT_TRUE(loaded.has_value());
    // The written keys take the file's values ...
    EXPECT_FLOAT_EQ(loaded->reflections.maxDistance, 250.0F);
    EXPECT_FLOAT_EQ(loaded->bloom.strength, 0.1F);
    EXPECT_TRUE(loaded->toneMapping.op == ToneMapOperator::None);
    EXPECT_FLOAT_EQ(loaded->toneMapping.exposure, 2.0F);
    // ... and every missing one keeps the shipped default.
    EXPECT_TRUE(loaded->reflections.enabled);
    EXPECT_EQ(loaded->reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(loaded->reflections.stepScale, 12.0F);
    EXPECT_FLOAT_EQ(loaded->reflections.thickness, 0.05F);
    EXPECT_EQ(loaded->shadows.resolution, 4096);
    EXPECT_EQ(loaded->shadows.pointResolution, 1024);
    EXPECT_FLOAT_EQ(loaded->bloom.threshold, 1.0F);
    EXPECT_FLOAT_EQ(loaded->bloom.radius, 1.0F);
    std::filesystem::remove(path);
}

// REQ-264
TEST(GraphicsSettingsFile, AMissingFileFallsBackToTheShippedDefaults) {
    // Engine side: a path with no file loads as nullopt, silently.
    const std::filesystem::path absent =
        std::filesystem::temp_directory_path() /
        "mechapunk-graphics-settings-absent.json";
    std::filesystem::remove(absent);
    EXPECT_FALSE(LoadRenderSettings(absent, GameDefaultRenderSettings())
                     .has_value());

    // Game side: through the real wiring - the user data directory's base
    // redirected to a temp path - a directory without the file loads the
    // shipped defaults, and a store lands under it and reads back.
    const ScopedUserDataBase redirected{"missing-file"};
    const RenderSettings loaded = LoadGraphicsSettings();
    EXPECT_TRUE(loaded.reflections.enabled);
    EXPECT_EQ(loaded.reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(loaded.reflections.maxDistance, 1000.0F);
    EXPECT_EQ(loaded.shadows.resolution, 4096);
    EXPECT_FLOAT_EQ(loaded.bloom.strength, 0.4F);
    EXPECT_TRUE(loaded.toneMapping.op == ToneMapOperator::Aces);

    RenderSettings edited = loaded;
    edited.reflections.maxDistance = 500.0F;
    edited.toneMapping.op = ToneMapOperator::Reinhard;
    ASSERT_TRUE(StoreGraphicsSettings(edited));
    const RenderSettings again = LoadGraphicsSettings();
    EXPECT_FLOAT_EQ(again.reflections.maxDistance, 500.0F);
    EXPECT_TRUE(again.toneMapping.op == ToneMapOperator::Reinhard);
}

// REQ-264
TEST(GraphicsSettingsFile, AFileWithUnknownKeysLoadsTheKnownOnes) {
    // The file is a cache of preferences, not a contract with other
    // software: a newer version may add keys, an older game ignores them -
    // the known keys load, the unknown ones pass through at every level.
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        "mechapunk-graphics-settings-unknown.json";
    std::filesystem::remove(path);
    {
        std::ofstream file(path);
        file << R"JSON({
  "shadows": { "resolution": 2048, "futureSetting": 7 },
  "reflections": { "maxDistance": 800.0, "legacyName": true },
  "futureSection": { "anything": 1 }
}
)JSON";
    }
    const std::optional<RenderSettings> loaded =
        LoadRenderSettings(path, GameDefaultRenderSettings());
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->shadows.resolution, 2048);
    EXPECT_FLOAT_EQ(loaded->reflections.maxDistance, 800.0F);
    // Everything the file leaves out keeps the shipped default.
    EXPECT_EQ(loaded->shadows.pointResolution, 1024);
    EXPECT_TRUE(loaded->reflections.enabled);
    EXPECT_FLOAT_EQ(loaded->bloom.strength, 0.4F);
    std::filesystem::remove(path);
}

// REQ-264
TEST(GraphicsSettingsFile, AHandEditedOutOfRangeFileIsClampedOnLoad) {
    // The engine loads a hand-edited file as it stands; the game's clamp is
    // what keeps an out-of-range value out of the renderer and the next
    // store (contracts/render-settings-file.md, read rules' last row).
    const ScopedUserDataBase redirected{"out-of-range"};
    const std::filesystem::path path = DefaultRenderSettingsPath();
    {
        std::ofstream file(path);
        file << R"JSON({
  "shadows": { "resolution": 77777, "pointResolution": 3 },
  "reflections": { "maxDistance": 99999.0, "stepScale": 0.0, "maxSteps": 1000 },
  "bloom": { "strength": 2.0, "threshold": -1.0, "radius": 10.0 },
  "toneMapping": { "op": "Aces", "exposure": 9.0 }
}
)JSON";
    }
    const RenderSettings loaded = LoadGraphicsSettings();
    EXPECT_EQ(loaded.shadows.resolution, 4096);
    EXPECT_EQ(loaded.shadows.pointResolution, 1024);
    EXPECT_FLOAT_EQ(loaded.reflections.maxDistance, 5000.0F);
    EXPECT_FLOAT_EQ(loaded.reflections.stepScale, 1.0F);
    EXPECT_EQ(loaded.reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(loaded.bloom.strength, 0.5F);
    EXPECT_FLOAT_EQ(loaded.bloom.threshold, 0.0F);
    EXPECT_FLOAT_EQ(loaded.bloom.radius, 3.0F);
    EXPECT_FLOAT_EQ(loaded.toneMapping.exposure, 4.0F);
}

namespace {

// A collection off its shipped default in every group, inside the ranges.
RenderSettings EditedCollection() {
    RenderSettings edited = GameDefaultRenderSettings();
    edited.reflections.enabled = false;
    edited.reflections.maxDistance = 123.0F;
    edited.reflections.stepScale = 2.0F;
    edited.reflections.maxSteps = 16;
    edited.shadows.resolution = 512;
    edited.shadows.pointResolution = 128;
    edited.bloom.strength = 0.05F;
    edited.bloom.radius = 2.5F;
    edited.toneMapping.op = ToneMapOperator::Reinhard;
    edited.toneMapping.exposure = -3.0F;
    return edited;
}

void ExpectSame(const RenderSettings& left, const RenderSettings& right) {
    EXPECT_EQ(left.reflections.enabled, right.reflections.enabled);
    EXPECT_FLOAT_EQ(left.reflections.maxDistance,
                    right.reflections.maxDistance);
    EXPECT_FLOAT_EQ(left.reflections.stepScale, right.reflections.stepScale);
    EXPECT_EQ(left.reflections.maxSteps, right.reflections.maxSteps);
    EXPECT_EQ(left.shadows.resolution, right.shadows.resolution);
    EXPECT_EQ(left.shadows.pointResolution, right.shadows.pointResolution);
    EXPECT_FLOAT_EQ(left.bloom.strength, right.bloom.strength);
    EXPECT_FLOAT_EQ(left.bloom.threshold, right.bloom.threshold);
    EXPECT_FLOAT_EQ(left.bloom.radius, right.bloom.radius);
    EXPECT_TRUE(left.toneMapping.op == right.toneMapping.op);
    EXPECT_FLOAT_EQ(left.toneMapping.exposure, right.toneMapping.exposure);
}

}  // namespace

// REQ-267
TEST(GraphicsSettingsDraft, AnEditStaysInTheDraftUntilItIsSaved) {
    const ScopedUserDataBase redirected{"draft-edit"};
    GraphicsSettings settings;
    settings.Open();
    settings.Draft() = EditedCollection();
    // Nothing is in effect and nothing is on disk yet.
    ExpectSame(settings.Committed(), GameDefaultRenderSettings());
    EXPECT_FALSE(std::filesystem::exists(DefaultRenderSettingsPath()));

    EXPECT_TRUE(settings.Save());
    ExpectSame(settings.Committed(), EditedCollection());
    ExpectSame(LoadGraphicsSettings(), EditedCollection());
}

// The menu edits the run's one collection, with no renderer about: a city
// started next takes what was saved there, a cancelled edit after it changes
// nothing, and the next run of the game finds it on disk.
// REQ-266
TEST(GraphicsSettingsDraft, WhatTheMenuSavesHoldsForTheNextCityAndTheNextRun) {
    const ScopedUserDataBase redirected{"draft-menu"};
    {
        GraphicsSettings run(LoadGraphicsSettings());
        ExpectSame(run.Committed(), GameDefaultRenderSettings());
        GraphicsSettings& menu = run;
        menu.Open();
        menu.Draft() = EditedCollection();
        ASSERT_TRUE(menu.Save());
        menu.Open();
        menu.Draft().bloom.strength = 0.1F;
        menu.Cancel();
        const GraphicsSettings& city = run;
        ExpectSame(city.Committed(), EditedCollection());
    }
    const GraphicsSettings nextRun(LoadGraphicsSettings());
    ExpectSame(nextRun.Committed(), EditedCollection());
}

// REQ-267
TEST(GraphicsSettingsDraft, CancelDropsEveryEditAndStoresNothing) {
    const ScopedUserDataBase redirected{"draft-cancel"};
    GraphicsSettings settings(EditedCollection());
    settings.Open();
    settings.Draft().reflections.maxDistance = 4000.0F;
    settings.Draft().shadows.resolution = 2048;
    settings.Cancel();
    ExpectSame(settings.Committed(), EditedCollection());
    ExpectSame(settings.Draft(), EditedCollection());
    EXPECT_FALSE(std::filesystem::exists(DefaultRenderSettingsPath()));
}

// REQ-267
TEST(GraphicsSettingsDraft, OpeningStartsFromTheCommittedCollection) {
    // An edit abandoned without Cancel - the window closed under the
    // screen - never shows up the next time the screen opens.
    GraphicsSettings settings(EditedCollection());
    settings.Draft().bloom.strength = 0.5F;
    settings.Open();
    ExpectSame(settings.Draft(), EditedCollection());
}

// REQ-265 REQ-267
TEST(GraphicsSettingsDraft, ResetChangesOnlyTheDraft) {
    const ScopedUserDataBase redirected{"draft-reset"};
    GraphicsSettings settings(EditedCollection());
    settings.Open();
    settings.Reset();
    ExpectSame(settings.Draft(), GameDefaultRenderSettings());
    ExpectSame(settings.Committed(), EditedCollection());
    EXPECT_FALSE(std::filesystem::exists(DefaultRenderSettingsPath()));
    // Cancel after a reset brings the earlier values back ...
    settings.Cancel();
    ExpectSame(settings.Draft(), EditedCollection());
    // ... and Save after one stores the shipped collection.
    settings.Reset();
    EXPECT_TRUE(settings.Save());
    ExpectSame(settings.Committed(), GameDefaultRenderSettings());
    ExpectSame(LoadGraphicsSettings(), GameDefaultRenderSettings());
}

// REQ-267
TEST(GraphicsSettingsDraft, SaveClampsWhatItCommits) {
    const ScopedUserDataBase redirected{"draft-clamp"};
    GraphicsSettings settings;
    settings.Open();
    settings.Draft().reflections.maxDistance = 99999.0F;
    settings.Draft().shadows.resolution = 700;
    EXPECT_TRUE(settings.Save());
    EXPECT_FLOAT_EQ(settings.Committed().reflections.maxDistance, 5000.0F);
    EXPECT_EQ(settings.Committed().shadows.resolution, 512);
    EXPECT_EQ(settings.Committed().shadows.pointResolution, 128);
    ExpectSame(settings.Draft(), settings.Committed());
}

// REQ-267
TEST(GraphicsSettingsDraft, AFailedWriteKeepsTheValuesForTheSession) {
    const ScopedUserDataBase redirected{"draft-failed-write"};
    // A directory stands where the file belongs, so the write fails.
    std::filesystem::create_directories(DefaultRenderSettingsPath());
    GraphicsSettings settings;
    settings.Open();
    settings.Draft() = EditedCollection();
    EXPECT_FALSE(settings.Save());
    ExpectSame(settings.Committed(), EditedCollection());
}
