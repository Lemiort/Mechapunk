// The update check itself (task AJ4) and the download's flow (task AJ5,
// reworked by decision 14): the downloads, the logs and the comparison the
// menu's workers call. The pure parts - the version comparison, the parse
// of the release JSON - are header-inline in Updater.hpp and the update's
// files in UpdateFiles.hpp; the download runs the curl the OS carries on
// both platforms through the process line in Platform.hpp, so this file
// needs no OS header of its own.

#include <spdlog/spdlog.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "Platform.hpp"
#include "UpdateFiles.hpp"
#include "Updater.hpp"
#include "UserData.hpp"

namespace mechapunk {
namespace {

// The public repository's releases endpoint: the check asks whether a
// newer version stands (decisions 1 and 9). Unauthenticated calls are
// rate-limited to 60 an hour, enough for a start-up check.
constexpr const char* kReleasesLatestUrl =
    "https://api.github.com/repos/Lemiort/Mechapunk/releases/latest";

// The curl the OS carries (decision 14): Windows 10 1803 and later ship it
// in System32, every Linux carries it beside the system. -f fails on HTTP
// error statuses, -sS stays quiet but speaks up, -L follows the redirect to
// the download host, -o writes the file. True when curl exits 0.
bool DownloadWithCurl(const std::string& url,
                      const std::filesystem::path& destination) {
    return RunProcessSync("curl", {"-fsSL", "-o", destination.string(), url});
}

}  // namespace

UpdateCheckResult CheckLatestRelease() {
    UpdateCheckResult result;

    // The JSON lands in the update folder under the user data directory,
    // beside where task AJ5 stages the download.
    const std::filesystem::path updateDirectory =
        UserDataDirectory() / "update";
    std::error_code ec;
    std::filesystem::create_directories(updateDirectory, ec);
    const std::filesystem::path jsonPath = updateDirectory / "latest.json";

    // The download blocks - it runs on the menu's worker, never on the
    // thread that draws. No network, no release (the endpoint answers 404
    // while the repository holds none) or any HTTP error: the same silent
    // answer, logged once (decision 9).
    if (!DownloadWithCurl(kReleasesLatestUrl, jsonPath)) {
        spdlog::info("Update check: no release known (the download failed).");
        return result;
    }

    std::ifstream file(jsonPath);
    const std::string jsonText((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
    const std::optional<LatestRelease> release = ParseLatestRelease(jsonText);
    if (!release) {
        spdlog::info("Update check: no release known (latest.json unreadable "
                     "or without a zip asset).");
        return result;
    }

    // The tag against the compiled-in version (decision 8): the release
    // wins when it is newer, and the menu shows nothing otherwise. The
    // asset URLs ride along for the Update button's click (task AJ5).
    result.answered = true;
    result.latestVersion = release->tagVersion;
    result.zipUrl = release->zipUrl;
    result.sha256Url = release->sha256Url;
    result.updateAvailable =
        CompareVersions(release->tagVersion, MECHAPUNK_RELEASE_VERSION) > 0;
    if (result.updateAvailable) {
        spdlog::info("Update check: Mechapunk {} stands (this is {}).",
                     release->tagVersion, MECHAPUNK_RELEASE_VERSION);
    } else {
        spdlog::debug("Update check: up to date ({}).", release->tagVersion);
    }
    return result;
}

UpdateFlowState DownloadAndStageUpdate(const std::string& zipUrl,
                                       const std::string& sha256Url) {
    const std::filesystem::path updateDirectory =
        UserDataDirectory() / "update";
    std::error_code ec;
    std::filesystem::create_directories(updateDirectory, ec);

    // The download (decision 10): the zip and its .sha256 asset into the
    // update folder, under the names the release serves them by.
    const std::string zipName = AssetFileName(zipUrl);
    const std::filesystem::path zipPath = updateDirectory / zipName;
    const std::filesystem::path hashPath = updateDirectory / (zipName + ".sha256");
    if (!DownloadWithCurl(zipUrl, zipPath) ||
        !DownloadWithCurl(sha256Url, hashPath)) {
        spdlog::info("Update: download failed ({}).", zipUrl);
        return UpdateFlowState::Failed;
    }

    // The hash check (decision 10): a mismatch deletes both files and
    // logs - an unverified update is no update at all.
    if (!VerifyUpdateHash(zipPath, hashPath)) {
        spdlog::info("Update: the zip's hash does not match its .sha256; "
                     "both deleted.");
        std::filesystem::remove(zipPath, ec);
        std::filesystem::remove(hashPath, ec);
        return UpdateFlowState::Failed;
    }

    // The staging (decision 10, reworked by decision 14): the zip
    // extracted into the staging folder with miniz, then the marker the
    // updater exe looks for. The updater applies it when the game closes.
    if (!StageUpdate(zipPath, updateDirectory / kUpdateStagingName,
                     updateDirectory / kUpdateMarkerName)) {
        spdlog::info("Update: staging failed.");
        return UpdateFlowState::Failed;
    }
    spdlog::info("Update: staged - the updater applies it when the game "
                 "closes.");
    return UpdateFlowState::Staged;
}

}  // namespace mechapunk
