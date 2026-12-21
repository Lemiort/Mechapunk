// The update's files (task AJ5, reworked by decision 14): the hash check
// and the staging on hand-made files - a zip built with miniz, the library
// the staging itself extracts with, a wrong hash, a re-stage over old
// junk. The download runs the curl the OS carries and is checked in the
// game. Everything here is portable: layout_tests reads it on ubuntu.

#include <gtest/gtest.h>

#include <miniz/miniz.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

#include "UpdateFiles.hpp"

using namespace mechapunk;
namespace fs = std::filesystem;

namespace {

// The SHA256 of "abc" and of the empty file, kept here as the fixed
// points the tree's own SHA256 is compared against (the RFC 6234
// vectors).
constexpr const char* kAbcSha256 =
    "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
constexpr const char* kEmptySha256 =
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

// A zip built the way task AJ7's publish script builds one: miniz writes
// the entries the bundle folder holds, the folder inside, a couple of
// files under it.
fs::path MakeBundleZip(const fs::path& root) {
    const fs::path zip = root / "Mechapunk-0.2.0.zip";
    const std::string zipName = zip.string();
    mz_zip_archive archive{};
    EXPECT_TRUE(mz_zip_writer_init_file(&archive, zipName.c_str(), 0));
    EXPECT_TRUE(mz_zip_writer_add_mem(&archive, "Mechapunk-0.2.0/mechapunk.exe",
                                      "exe", 3, MZ_DEFAULT_LEVEL));
    EXPECT_TRUE(mz_zip_writer_add_mem(
        &archive, "Mechapunk-0.2.0/textures/splash.png", "png", 3,
        MZ_DEFAULT_LEVEL));
    EXPECT_TRUE(mz_zip_writer_finalize_archive(&archive));
    EXPECT_TRUE(mz_zip_writer_end(&archive));
    return zip;
}

}  // namespace

// The fixture gives every test its own temporary root: ctest runs the
// discovered tests as separate processes, so the name carries randomness
// and SetUp cleans whatever a previous run of the same name left.
class UpdateFilesTest : public ::testing::Test {
protected:
    void SetUp() override {
        root_ = fs::temp_directory_path() /
                ("mechapunk-update-files-" +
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

TEST_F(UpdateFilesTest, TheHashOfHandMadeFiles) {
    const fs::path abc = root_ / "abc.bin";
    {
        std::ofstream file(abc, std::ios::binary);
        file << "abc";
    }
    EXPECT_EQ(ComputeFileSha256(abc), std::string(kAbcSha256));

    const fs::path empty = root_ / "empty.bin";
    {
        std::ofstream file(empty, std::ios::binary);
    }
    EXPECT_EQ(ComputeFileSha256(empty), std::string(kEmptySha256));
}

// A file long enough to cross the block boundary: 1000 'a' bytes, the
// published digest of that input (FIPS 180-4 example style, computed
// once with sha256sum and pinned here).
TEST_F(UpdateFilesTest, TheHashAcrossBlockBoundaries) {
    const fs::path file = root_ / "long.bin";
    {
        std::ofstream out(file, std::ios::binary);
        for (int index = 0; index < 1000; ++index) {
            out << 'a';
        }
    }
    EXPECT_EQ(ComputeFileSha256(file), std::string(
        "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3"));
}

TEST_F(UpdateFilesTest, AFileThatIsNotThereHashesToNothing) {
    EXPECT_FALSE(ComputeFileSha256(root_ / "missing.bin").has_value());
}

TEST(ParseHashWord, TheFormatsTheHashFileArrivesIn) {
    // Bare hex, sha256sum-style "hex  filename" and PowerShell's
    // Algorithm/Hash lines all read the same.
    EXPECT_EQ(ParseHashWord(kAbcSha256), std::string(kAbcSha256));
    EXPECT_EQ(ParseHashWord(std::string(kAbcSha256) + "  Mechapunk.zip\n"),
              std::string(kAbcSha256));
    EXPECT_EQ(
        ParseHashWord(std::string("Algorithm: SHA256\nHash: ") + kAbcSha256),
        std::string(kAbcSha256));

    // Upper case reads the same as lower.
    std::string upper(kAbcSha256);
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](char character) {
                       return static_cast<char>(
                           std::toupper(static_cast<unsigned char>(character)));
                   });
    EXPECT_EQ(ParseHashWord(upper), std::string(kAbcSha256));

    // Nothing hex-shaped: nothing.
    EXPECT_EQ(ParseHashWord("not a hash"), "");
    EXPECT_EQ(ParseHashWord(""), "");
}

// REQ-236
TEST_F(UpdateFilesTest, TheZipAgainstItsHashFile) {
    const fs::path zip = root_ / "Mechapunk-0.2.0.zip";
    {
        std::ofstream file(zip, std::ios::binary);
        file << "abc";
    }
    const fs::path good = root_ / "good.sha256";
    {
        std::ofstream file(good);
        file << kAbcSha256 << "  Mechapunk-0.2.0.zip\n";
    }
    EXPECT_TRUE(VerifyUpdateHash(zip, good));

    const fs::path wrong = root_ / "wrong.sha256";
    {
        std::ofstream file(wrong);
        file << kEmptySha256 << "\n";
    }
    EXPECT_FALSE(VerifyUpdateHash(zip, wrong));

    // A missing hash file or a missing zip answers false all the same.
    EXPECT_FALSE(VerifyUpdateHash(zip, root_ / "missing.sha256"));
    EXPECT_FALSE(VerifyUpdateHash(root_ / "missing.zip", good));
}

TEST_F(UpdateFilesTest, StagingExtractsAndMarks) {
    const fs::path zip = MakeBundleZip(root_);
    const fs::path staging = root_ / kUpdateStagingName;
    const fs::path marker = root_ / kUpdateMarkerName;

    EXPECT_TRUE(StageUpdate(zip, staging, marker));

    // The zip's tree landed under the staging folder, and the marker
    // stands for the updater exe (decision 14).
    EXPECT_TRUE(fs::exists(staging / "Mechapunk-0.2.0" / "mechapunk.exe"));
    EXPECT_TRUE(fs::exists(staging / "Mechapunk-0.2.0" / "textures" /
                           "splash.png"));
    EXPECT_TRUE(fs::exists(marker));
}

TEST_F(UpdateFilesTest, AFlatZipStagesOverTheStagingFolderItself) {
    // A zip without folders inside: the entries land right under staging.
    const fs::path zip = root_ / "flat.zip";
    const std::string zipName = zip.string();
    mz_zip_archive archive{};
    ASSERT_TRUE(mz_zip_writer_init_file(&archive, zipName.c_str(), 0));
    ASSERT_TRUE(mz_zip_writer_add_mem(&archive, "mechapunk.exe", "exe", 3,
                                      MZ_DEFAULT_LEVEL));
    ASSERT_TRUE(mz_zip_writer_finalize_archive(&archive));
    ASSERT_TRUE(mz_zip_writer_end(&archive));

    const fs::path staging = root_ / kUpdateStagingName;
    EXPECT_TRUE(StageUpdate(zip, staging, root_ / kUpdateMarkerName));
    EXPECT_TRUE(fs::exists(staging / "mechapunk.exe"));
}

TEST_F(UpdateFilesTest, ARestageCleansWhatAnEarlierAttemptLeft) {
    const fs::path zip = MakeBundleZip(root_);
    const fs::path staging = root_ / kUpdateStagingName;
    fs::create_directories(staging);
    {
        std::ofstream(staging / "junk.txt") << "old";
    }

    EXPECT_TRUE(StageUpdate(zip, staging, root_ / kUpdateMarkerName));
    EXPECT_FALSE(fs::exists(staging / "junk.txt"));
    EXPECT_TRUE(fs::exists(staging / "Mechapunk-0.2.0" / "mechapunk.exe"));
}

TEST_F(UpdateFilesTest, AZipThatIsNotThereFailsTheStage) {
    const fs::path marker = root_ / kUpdateMarkerName;
    EXPECT_FALSE(StageUpdate(root_ / "missing.zip", root_ / kUpdateStagingName,
                             marker));
    // The stage failed before the marker: no update stands.
    EXPECT_FALSE(fs::exists(marker));
}

// Decision 20: every install checks and stages by itself.
// REQ-239
TEST_F(UpdateFilesTest, TheInstallKeyStandsPerInstallFolder) {
    const fs::path first = root_ / "install-a";
    const fs::path second = root_ / "install-b";
    fs::create_directories(first);
    fs::create_directories(second);

    const std::string key = UpdateFolderKey(first);
    // The same folder keys the same everywhere...
    EXPECT_EQ(UpdateFolderKey(first), key);
    // ...and a different folder keys differently.
    EXPECT_NE(UpdateFolderKey(second), key);
    // Sixteen lower-case hex characters - a folder name safe anywhere.
    ASSERT_EQ(key.size(), 16u);
    EXPECT_TRUE(std::all_of(key.begin(), key.end(), [](char character) {
        return (character >= '0' && character <= '9') ||
               (character >= 'a' && character <= 'f');
    }));
}

TEST_F(UpdateFilesTest, TheUpdateFolderStandsUnderTheInstallKey) {
    const fs::path install = root_ / "install";
    fs::create_directories(install);
    const fs::path update = UpdateDirectoryFor(root_, install);
    EXPECT_EQ(update, root_ / "update" / UpdateFolderKey(install));
    // Two installs stand side by side under update, never in one another's
    // folder.
    EXPECT_NE(UpdateDirectoryFor(root_, root_ / "install-2"), update);
}

TEST_F(UpdateFilesTest, TheSweepTakesTheSharedLayoutsLeftovers) {
    const fs::path updateRoot = root_ / "update";
    fs::create_directories(updateRoot / kUpdateStagingName / "Mechapunk-0.1.3");
    {
        std::ofstream(updateRoot / "Mechapunk-0.1.3.zip") << "zip";
        std::ofstream(updateRoot / "Mechapunk-0.1.3.zip.sha256") << "hash";
        std::ofstream(updateRoot / "latest.json") << "{}";
        std::ofstream(updateRoot / kUpdateMarkerName) << "marker";
        std::ofstream(updateRoot / kUpdateStagingName / "Mechapunk-0.1.3" /
                      "file.txt") << "payload";
        // A per-install folder (decision 20) stands beside the old-layout
        // names and survives the sweep with its files.
        fs::create_directories(updateRoot / "0123456789abcdef");
        std::ofstream(updateRoot / "0123456789abcdef" / "pending") << "keep";
    }

    SweepOldUpdateLayout(updateRoot);

    EXPECT_FALSE(fs::exists(updateRoot / "Mechapunk-0.1.3.zip"));
    EXPECT_FALSE(fs::exists(updateRoot / "Mechapunk-0.1.3.zip.sha256"));
    EXPECT_FALSE(fs::exists(updateRoot / "latest.json"));
    EXPECT_FALSE(fs::exists(updateRoot / kUpdateMarkerName));
    EXPECT_FALSE(fs::exists(updateRoot / kUpdateStagingName));
    EXPECT_TRUE(fs::exists(updateRoot / "0123456789abcdef" / "pending"));
}
