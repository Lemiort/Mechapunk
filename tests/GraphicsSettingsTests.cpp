// The graphics settings' pure parts (task G1): the shipped collection and
// the clamps that bound every exposed control - the menu (REQ-265) edits
// within them and a loaded file passes through them once. The window's
// ImGui body is verified by build plus the user in the game
// (quickstart.md), not here.
// REQ-264 REQ-265

#include <gtest/gtest.h>

#include "GraphicsSettings.hpp"

using namespace mechapunk;

// REQ-264
TEST(GameDefaultRenderSettings, TheShippedCollection) {
    const RenderSettings settings = GameDefaultRenderSettings();
    // Reflections at the mirror-street testing's values; the roughness gate
    // stays at the engine's defaults.
    EXPECT_TRUE(settings.reflections.enabled);
    EXPECT_EQ(settings.reflections.maxSteps, 128);
    EXPECT_FLOAT_EQ(settings.reflections.maxDistance, 1000.0F);
    EXPECT_FLOAT_EQ(settings.reflections.thickness, 0.05F);
    EXPECT_FLOAT_EQ(settings.reflections.stepScale, 12.0F);
    EXPECT_FLOAT_EQ(settings.reflections.roughnessStart, 0.45F);
    EXPECT_FLOAT_EQ(settings.reflections.roughnessEnd, 0.75F);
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
    // The hidden constants pass through untouched.
    EXPECT_FLOAT_EQ(clamped.reflections.thickness, wild.reflections.thickness);
    EXPECT_FLOAT_EQ(clamped.reflections.roughnessStart, 0.45F);
    EXPECT_FLOAT_EQ(clamped.reflections.roughnessEnd, 0.75F);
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