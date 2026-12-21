// The update's mirror (decision 14), the updater's own replacement
// (decision 16) and the retry that runs them (decision 18): the plain
// std::filesystem work the old Mechapunk.bat handed to robocopy - the
// payload folder's place inside the staging folder, the mirror that copies
// what the payload holds over the install folder and deletes what it does
// not, leaving the updater's own running exe alone, the replacement that
// lands the payload's updater over the installed one, and the attempts
// that ride out a transient lock. Portable, so layout_tests reads it on
// ubuntu.

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

#include "UpdateApply.hpp"

using namespace updater;
namespace fs = std::filesystem;

// The own exe's name the mirror skips and the replacement replaces: the kit
// takes it from its caller, so the tests pick their own.
constexpr const char* kOwnExe = "fake-updater.exe";

namespace {

void WriteFile(const fs::path& path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path);
    file << text;
}

std::string ReadFile(const fs::path& path) {
    std::ifstream file(path);
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
}

}  // namespace

// The fixture gives every test its own temporary root: ctest runs the
// discovered tests as separate processes, so the name carries randomness
// and SetUp cleans whatever a previous run of the same name left.
class UpdateApplyTest : public ::testing::Test {
protected:
    void SetUp() override {
        root_ = fs::temp_directory_path() /
                ("mechapunk-update-apply-" +
                 std::to_string(std::random_device{}()));
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_, ec);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(root_, ec);
    }

    fs::path root_;
};

TEST_F(UpdateApplyTest, ThePayloadIsTheStagingFolderHoldingOneFolder) {
    // The bundle's zip carries Mechapunk-<version>/ inside: that folder is
    // the payload.
    const fs::path staging = root_ / "staging";
    WriteFile(staging / "Mechapunk-0.2.0" / "mechapunk.exe", "exe");
    EXPECT_EQ(ResolvePayloadDir(staging),
              staging / "Mechapunk-0.2.0");

    // A flat staging folder is its own payload.
    const fs::path flat = root_ / "flat";
    WriteFile(flat / "mechapunk.exe", "exe");
    EXPECT_EQ(ResolvePayloadDir(flat), flat);

    // One holding several folders is its own payload too.
    const fs::path many = root_ / "many";
    fs::create_directories(many / "one");
    fs::create_directories(many / "two");
    EXPECT_EQ(ResolvePayloadDir(many), many);
}

// REQ-237
TEST_F(UpdateApplyTest, TheMirrorCopiesOverAndDeletesWhatThePayloadLacks) {
    const fs::path staging = root_ / "staging";
    const fs::path payload = staging / "Mechapunk-0.2.0";
    const fs::path install = root_ / "install";

    // The install holds an old tree: a file the payload replaces, one it
    // does not hold (stale, must go), and a nested folder of its own.
    WriteFile(install / "mechapunk.exe", "old exe");
    WriteFile(install / "stale.txt", "old");
    WriteFile(install / "textures" / "old.png", "old");

    // The payload holds the new exe and a fresh texture.
    WriteFile(payload / "mechapunk.exe", "new exe");
    WriteFile(payload / "textures" / "splash.png", "new");

    EXPECT_TRUE(MirrorStagingToInstall(payload, install, kOwnExe));

    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "new exe");
    EXPECT_EQ(ReadFile(install / "textures" / "splash.png"), "new");
    EXPECT_FALSE(fs::exists(install / "stale.txt"));
    EXPECT_FALSE(fs::exists(install / "textures" / "old.png"));
    // The emptied folder prunes itself.
    EXPECT_FALSE(fs::exists(install / "models"));
}

TEST_F(UpdateApplyTest, TheMirrorLeavesItsOwnExeAlone) {
    // The mirror skips the updater's own exe while it runs, payload side
    // and install side alike - the old bat's /XF role. Decision 16's
    // ReplaceOwnUpdater lands the payload's copy after the mirror; the
    // skip stands because a running exe cannot be overwritten.
    const fs::path staging = root_ / "staging";
    const fs::path payload = staging / "Mechapunk-0.2.0";
    const fs::path install = root_ / "install";

    WriteFile(payload / kOwnExe, "payload copy");
    WriteFile(payload / "mechapunk.exe", "new exe");
    WriteFile(install / kOwnExe, "running copy");

    EXPECT_TRUE(MirrorStagingToInstall(payload, install, kOwnExe));
    EXPECT_EQ(ReadFile(install / kOwnExe), "running copy");
    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "new exe");
}

// REQ-238
TEST_F(UpdateApplyTest, TheUpdaterReplacesItsOwnExeAfterTheMirror) {
    // Decision 16: the payload's updater lands over the running exe's
    // path - renamed aside, copied over, the old removed - and nothing
    // lingers under the aside's name.
    const fs::path staging = root_ / "staging";
    const fs::path payload = staging / "Mechapunk-0.2.0";
    const fs::path install = root_ / "install";
    WriteFile(payload / kOwnExe, "payload copy");
    WriteFile(install / kOwnExe, "running copy");

    EXPECT_TRUE(ReplaceOwnUpdater(payload, install, kOwnExe));
    EXPECT_EQ(ReadFile(install / kOwnExe), "payload copy");
    EXPECT_FALSE(fs::exists(install / (std::string(kOwnExe) + ".old")));
}

TEST_F(UpdateApplyTest, TheUpdaterLeavesItsOwnExeWhenThePayloadLacksIt) {
    // A payload without an updater leaves the installed one alone.
    const fs::path payload = root_ / "payload";
    const fs::path install = root_ / "install";
    WriteFile(install / kOwnExe, "running copy");

    EXPECT_TRUE(ReplaceOwnUpdater(payload, install, kOwnExe));
    EXPECT_EQ(ReadFile(install / kOwnExe), "running copy");
}

TEST_F(UpdateApplyTest, TheUpdaterCopiesWhenNoUpdaterIsInstalled) {
    // The install folder holds the game but no updater yet.
    const fs::path payload = root_ / "payload";
    const fs::path install = root_ / "install";
    WriteFile(payload / kOwnExe, "payload copy");
    WriteFile(install / "mechapunk.exe", "game");

    EXPECT_TRUE(ReplaceOwnUpdater(payload, install, kOwnExe));
    EXPECT_EQ(ReadFile(install / kOwnExe), "payload copy");
}

// REQ-238
TEST_F(UpdateApplyTest, AFailedReplacementLeavesTheOldExeInPlace) {
    // A rename that cannot land - a folder sits on the aside's name -
    // leaves the installed exe untouched: the answer is false and the
    // marker stands for the next clean exit.
    const fs::path payload = root_ / "payload";
    const fs::path install = root_ / "install";
    WriteFile(payload / kOwnExe, "payload copy");
    WriteFile(install / kOwnExe, "running copy");
    fs::create_directories(
        install / (std::string(kOwnExe) + ".old") / "blocker");

    EXPECT_FALSE(ReplaceOwnUpdater(payload, install, kOwnExe));
    EXPECT_EQ(ReadFile(install / kOwnExe), "running copy");
}

TEST_F(UpdateApplyTest, AMirrorOntoNothingBuildsTheInstallFolder) {
    const fs::path staging = root_ / "staging";
    const fs::path install = root_ / "install";
    WriteFile(staging / "mechapunk.exe", "exe");

    EXPECT_TRUE(MirrorStagingToInstall(staging, install, kOwnExe));
    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "exe");
}

// Decision 18's retry: the attempts run until one holds, the pause between
// them belongs to the caller's shape, and giving up leaves the answer false
// - the marker stands. The tests pass a zero delay so none sleeps.

// REQ-237
TEST_F(UpdateApplyTest, TheRetryStopsAtTheFirstAttemptThatHolds) {
    std::size_t calls = 0;
    EXPECT_TRUE(ApplyWithRetry([&] { ++calls; return true; },
                               kApplyAttempts, std::chrono::milliseconds(0)));
    EXPECT_EQ(calls, 1U);
}

TEST_F(UpdateApplyTest, TheRetryKeepsTryingUntilOneHolds) {
    std::size_t calls = 0;
    EXPECT_TRUE(ApplyWithRetry(
        [&] { return ++calls >= 3; }, kApplyAttempts,
        std::chrono::milliseconds(0)));
    EXPECT_EQ(calls, 3U);
}

TEST_F(UpdateApplyTest, TheRetryGivesUpAfterItsLastAttempt) {
    std::size_t calls = 0;
    EXPECT_FALSE(ApplyWithRetry([&] { ++calls; return false; },
                                kApplyAttempts, std::chrono::milliseconds(0)));
    EXPECT_EQ(calls, kApplyAttempts);
}

TEST_F(UpdateApplyTest, TheRetryRidesOutATransientBlocker) {
    // A folder sits where the payload's file must land: the first mirror
    // answers a failure, the way a scan holding a freshly extracted file
    // does - and when the way clears, the retry lands the tree whole. The
    // attempt itself clears the way, as the scan's release would between
    // the updater's attempts.
    const fs::path staging = root_ / "staging";
    const fs::path payload = staging / "Mechapunk-0.2.0";
    const fs::path install = root_ / "install";
    WriteFile(payload / "mechapunk.exe", "new exe");
    fs::create_directories(install / "mechapunk.exe");

    std::size_t attempts = 0;
    const bool applied = ApplyWithRetry(
        [&] {
            ++attempts;
            if (attempts == 2) {
                std::error_code ec;
                fs::remove_all(install / "mechapunk.exe", ec);
            }
            return MirrorStagingToInstall(payload, install, kOwnExe);
        },
        kApplyAttempts, std::chrono::milliseconds(0));

    EXPECT_TRUE(applied);
    EXPECT_EQ(attempts, 2U);
    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "new exe");
}

// Decision 20's cleanup: the staging folder goes once the apply lands - the
// install folder is the source of truth from then on, and the host's data
// directory must not keep an update's worth of payload.
TEST_F(UpdateApplyTest, RemoveStagingTakesTheStagingFolder) {
    const fs::path staging = root_ / "staging";
    WriteFile(staging / "Mechapunk-0.2.0" / "mechapunk.exe", "exe");
    WriteFile(staging / "Mechapunk-0.2.0" / "textures" / "a.png", "png");

    EXPECT_TRUE(RemoveStaging(staging));
    EXPECT_FALSE(fs::exists(staging));
}

TEST_F(UpdateApplyTest, RemoveStagingAnswersTrueWhenThereIsNothing) {
    // A staging that is not there is already clean: true, no error raised.
    EXPECT_TRUE(RemoveStaging(root_ / "missing"));
}
