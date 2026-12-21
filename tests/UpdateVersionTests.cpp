// The update check's pure parts (task AJ4): the version comparison and the
// parse of the releases/latest JSON - newer, older, equal, a missing asset,
// malformed JSON (decision 9's cases). The check itself needs the network
// and the compiled-in version, and is checked in the game.

#include <gtest/gtest.h>

#include <optional>

#include "Updater.hpp"

using namespace mechapunk;

// REQ-235
TEST(CompareVersions, NewerOlderEqual) {
    EXPECT_GT(CompareVersions("0.2.0", "0.1.0"), 0);
    EXPECT_LT(CompareVersions("0.1.0", "0.2.0"), 0);
    EXPECT_EQ(CompareVersions("0.1.0", "0.1.0"), 0);
}

TEST(CompareVersions, TheTagsLeadingVIsIgnored) {
    EXPECT_GT(CompareVersions("v0.2.0", "0.1.0"), 0);
    EXPECT_EQ(CompareVersions("v0.1.0", "0.1.0"), 0);
}

TEST(CompareVersions, MissingComponentsCountAsZero) {
    EXPECT_EQ(CompareVersions("0.1", "0.1.0"), 0);
    EXPECT_EQ(CompareVersions("0.1.0", "0.1"), 0);
    // A trailing component the left does not carry counts as 0 there, so
    // the right's extra 1 makes it the newer one.
    EXPECT_LT(CompareVersions("0.1", "0.1.0.1"), 0);
}

TEST(CompareVersions, ComponentsCompareAsNumbers) {
    EXPECT_GT(CompareVersions("0.1.10", "0.1.2"), 0);
    EXPECT_GT(CompareVersions("1.0", "0.99"), 0);
    EXPECT_LT(CompareVersions("0.9.9", "0.10.0"), 0);
}

namespace {

// A releases/latest reply trimmed to the fields the check reads, with the
// unknown keys GitHub really sends kept in one place: the read must
// tolerate them (glaze errors on unknown keys by default).
constexpr const char* kReleaseJson = R"({
  "tag_name": "v0.2.0",
  "html_url": "https://github.test/Lemiort/Mechapunk/releases/tag/v0.2.0",
  "assets": [
    {
      "name": "Mechapunk-0.2.0.sha256",
      "size": 96,
      "browser_download_url": "https://github.test/Mechapunk-0.2.0.sha256"
    },
    {
      "name": "Mechapunk-0.2.0.zip",
      "size": 52428800,
      "browser_download_url": "https://github.test/Mechapunk-0.2.0.zip"
    }
  ]
})";

}  // namespace

// REQ-235
TEST(ParseLatestRelease, TheTagAndTheAssets) {
    const std::optional<LatestRelease> release = ParseLatestRelease(kReleaseJson);
    ASSERT_TRUE(release.has_value());
    EXPECT_EQ(release->tagVersion, "0.2.0");
    EXPECT_EQ(release->zipUrl, "https://github.test/Mechapunk-0.2.0.zip");
    EXPECT_EQ(release->sha256Url, "https://github.test/Mechapunk-0.2.0.sha256");
    // The parsed tag compares newer than the compiled-in one.
    EXPECT_GT(CompareVersions(release->tagVersion, "0.1.0"), 0);
}

TEST(ParseLatestRelease, NoSha256AssetIsNothingToOffer) {
    // The update cannot be verified without its hash file (decision 10),
    // so a release missing one offers nothing all the same.
    constexpr const char* kNoSha = R"({
  "tag_name": "v0.2.0",
  "assets": [
    {"name": "Mechapunk-0.2.0.zip",
     "browser_download_url": "https://github.test/Mechapunk-0.2.0.zip"}
  ]
})";
    EXPECT_FALSE(ParseLatestRelease(kNoSha).has_value());
}

TEST(AssetFileName, TheUrlsLastSegment) {
    EXPECT_EQ(AssetFileName("https://github.test/Lemiort/Mechapunk/releases/download/v0.2.0/Mechapunk-0.2.0.zip"),
              "Mechapunk-0.2.0.zip");
    EXPECT_EQ(AssetFileName("Mechapunk-0.2.0.zip.sha256"),
              "Mechapunk-0.2.0.zip.sha256");
}

TEST(ParseLatestRelease, NoZipAssetIsNothingToOffer) {
    constexpr const char* kNoZip = R"({
  "tag_name": "v0.2.0",
  "assets": [
    {"name": "Mechapunk-0.2.0.sha256",
     "browser_download_url": "https://github.test/Mechapunk-0.2.0.sha256"}
  ]
})";
    EXPECT_FALSE(ParseLatestRelease(kNoZip).has_value());
}

TEST(ParseLatestRelease, NoTagIsNothingToOffer) {
    constexpr const char* kNoTag = R"({
  "assets": [
    {"name": "Mechapunk-0.2.0.zip",
     "browser_download_url": "https://github.test/Mechapunk-0.2.0.zip"}
  ]
})";
    EXPECT_FALSE(ParseLatestRelease(kNoTag).has_value());
}

TEST(ParseLatestRelease, MalformedJsonIsNoUpdateKnown) {
    EXPECT_FALSE(ParseLatestRelease("{not json").has_value());
    EXPECT_FALSE(ParseLatestRelease("").has_value());
    // The 404 body a repository without releases answers.
    EXPECT_FALSE(ParseLatestRelease(R"({"message":"Not Found","status":"404"})")
                     .has_value());
}
