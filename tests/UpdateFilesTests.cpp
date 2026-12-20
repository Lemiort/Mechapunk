// The update's files (task AJ5, decision 10): the hash check and the
// staging on hand-made files - a zip built with the tar.exe the staging
// itself extracts with, a wrong hash, a re-stage over old junk. The
// download needs a real release and is checked in the game.

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

#include "UpdateFiles.hpp"

using namespace mechapunk;
namespace fs = std::filesystem;

namespace {

// The SHA256 of "abc" and of the empty file, kept here as the fixed
// points the bcrypt answer is compared against.
constexpr const char* kAbcSha256 =
    "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
constexpr const char* kEmptySha256 =
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

// A zip built the way task AJ7's publish script will build one: the
// bundle's folder inside, a couple of files under it.
fs::path MakeBundleZip(const fs::path& root) {
    const fs::path src = root / "src";
    const fs::path bundle = src / "Mechapunk-0.2.0";
    fs::create_directories(bundle / "textures");
    {
        std::ofstream(bundle / "Mechapunk.bat") << "@echo off\r\n";
    }
    {
        std::ofstream(bundle / "textures" / "splash.png", std::ios::binary)
            << "png";
    }
    const fs::path zip = root / "Mechapunk-0.2.0.zip";
    EXPECT_TRUE(RunTar(std::format(L"--format zip -cf \"{}\" -C \"{}\" .",
                                   zip.c_str(), src.c_str())));
    return zip;
}

std::string ReadText(const fs::path& path) {
    std::ifstream file(path);
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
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

TEST_F(UpdateFilesTest, StagingExtractsMarksAndWritesTheApplyScript) {
    const fs::path zip = MakeBundleZip(root_);
    const fs::path staging = root_ / kUpdateStagingName;
    const fs::path install = root_ / "install";
    const fs::path marker = root_ / kUpdateMarkerName;
    const fs::path script = root_ / kUpdateScriptName;

    EXPECT_TRUE(StageUpdate(zip, staging, install, marker, script));

    // The zip's one folder is the payload: its files landed under the
    // staging folder.
    EXPECT_TRUE(
        fs::exists(staging / "Mechapunk-0.2.0" / "Mechapunk.bat"));
    EXPECT_TRUE(fs::exists(staging / "Mechapunk-0.2.0" / "textures" /
                           "splash.png"));

    // The marker stands, and the apply script holds the concrete paths:
    // the payload's folder, the install folder, the marker to clear, and
    // the bat the mirror must not touch.
    EXPECT_TRUE(fs::exists(marker));
    const std::string text = ReadText(script);
    EXPECT_NE(text.find("robocopy"), std::string::npos);
    EXPECT_NE(text.find((staging / "Mechapunk-0.2.0").string()),
              std::string::npos);
    EXPECT_NE(text.find(install.string()), std::string::npos);
    EXPECT_NE(text.find(marker.string()), std::string::npos);
    EXPECT_NE(text.find("/XF Mechapunk.bat"), std::string::npos);
}

TEST_F(UpdateFilesTest, AFlatZipStagesOverTheStagingFolderItself) {
    // A zip without one folder inside: the payload is the staging folder.
    const fs::path src = root_ / "flat";
    fs::create_directories(src);
    {
        std::ofstream(src / "Mechapunk.exe") << "exe";
    }
    const fs::path zip = root_ / "flat.zip";
    ASSERT_TRUE(RunTar(std::format(L"--format zip -cf \"{}\" -C \"{}\" .",
                                   zip.c_str(), src.c_str())));

    const fs::path staging = root_ / kUpdateStagingName;
    const fs::path script = root_ / kUpdateScriptName;
    EXPECT_TRUE(StageUpdate(zip, staging, root_ / "install",
                            root_ / kUpdateMarkerName, script));
    EXPECT_TRUE(fs::exists(staging / "Mechapunk.exe"));
    EXPECT_NE(ReadText(script).find(staging.string()), std::string::npos);
}

TEST_F(UpdateFilesTest, ARestageCleansWhatAnEarlierAttemptLeft) {
    const fs::path zip = MakeBundleZip(root_);
    const fs::path staging = root_ / kUpdateStagingName;
    fs::create_directories(staging);
    {
        std::ofstream(staging / "junk.txt") << "old";
    }

    EXPECT_TRUE(StageUpdate(zip, staging, root_ / "install",
                            root_ / kUpdateMarkerName, root_ / kUpdateScriptName));
    EXPECT_FALSE(fs::exists(staging / "junk.txt"));
    EXPECT_TRUE(fs::exists(staging / "Mechapunk-0.2.0" / "Mechapunk.bat"));
}

TEST_F(UpdateFilesTest, AZipThatIsNotThereFailsTheStage) {
    const fs::path marker = root_ / kUpdateMarkerName;
    EXPECT_FALSE(StageUpdate(root_ / "missing.zip", root_ / kUpdateStagingName,
                             root_ / "install", marker,
                             root_ / kUpdateScriptName));
    // The stage failed before the marker: no update stands.
    EXPECT_FALSE(fs::exists(marker));
}
