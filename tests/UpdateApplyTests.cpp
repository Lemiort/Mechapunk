// The update's mirror (decision 14): the plain std::filesystem work the old
// Mechapunk.bat handed to robocopy - the payload folder's place inside the
// staging folder, and the mirror that copies what the payload holds over
// the install folder, deletes what it does not, and leaves the updater's
// own running exe alone. Portable, so layout_tests reads it on ubuntu.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <string>

#include "UpdateApply.hpp"

using namespace mechapunk;
namespace fs = std::filesystem;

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

    EXPECT_TRUE(MirrorStagingToInstall(payload, install, kUpdaterExeName));

    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "new exe");
    EXPECT_EQ(ReadFile(install / "textures" / "splash.png"), "new");
    EXPECT_FALSE(fs::exists(install / "stale.txt"));
    EXPECT_FALSE(fs::exists(install / "textures" / "old.png"));
    // The emptied folder prunes itself.
    EXPECT_FALSE(fs::exists(install / "models"));
}

TEST_F(UpdateApplyTest, TheMirrorLeavesItsOwnExeAlone) {
    // The updater's own exe ships with the bundle and never self-updates:
    // the mirror skips it while it runs, payload side and install side
    // alike - the old bat's /XF role.
    const fs::path staging = root_ / "staging";
    const fs::path payload = staging / "Mechapunk-0.2.0";
    const fs::path install = root_ / "install";

    WriteFile(payload / kUpdaterExeName, "payload copy");
    WriteFile(payload / "mechapunk.exe", "new exe");
    WriteFile(install / kUpdaterExeName, "running copy");

    EXPECT_TRUE(MirrorStagingToInstall(payload, install, kUpdaterExeName));
    EXPECT_EQ(ReadFile(install / kUpdaterExeName), "running copy");
    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "new exe");
}

TEST_F(UpdateApplyTest, AMirrorOntoNothingBuildsTheInstallFolder) {
    const fs::path staging = root_ / "staging";
    const fs::path install = root_ / "install";
    WriteFile(staging / "mechapunk.exe", "exe");

    EXPECT_TRUE(MirrorStagingToInstall(staging, install, kUpdaterExeName));
    EXPECT_EQ(ReadFile(install / "mechapunk.exe"), "exe");
}
