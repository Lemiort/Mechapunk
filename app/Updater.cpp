// The update check itself (task AJ4) and the download's flow (task AJ5):
// the downloads, the logs and the comparison the menu's workers call. The
// pure parts - the version comparison, the parse of the release JSON - are
// header-inline in Updater.hpp, the update's files in UpdateFiles.hpp; this
// file is the part that needs Windows.

// First of the includes: UpdateFiles.hpp defines NOMINMAX and the lean
// windows.h, which must land before urlmon.h's own windows.h chain or the
// min and max macros would follow it into this file.
#include "UpdateFiles.hpp"

#include <spdlog/spdlog.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

// The download is a Windows built-in (decision 11): urlmon's
// URLDownloadToFile - the spec said shell32, but the function lives in
// urlmon, and mingw's liburlmon.a is what links it. It fails on every HTTP
// error status and writes nothing: a repository without releases answers
// 404, and that lands here as any other failure - the silent answer the
// check wants (decision 9).
#include <urlmon.h>

#include "Updater.hpp"

#include "UserData.hpp"

namespace mechapunk {
namespace {

// The public repository's releases endpoint: the check asks whether a
// newer version stands (decisions 1 and 9). Unauthenticated calls are
// rate-limited to 60 an hour, enough for a start-up check.
constexpr const wchar_t* kReleasesLatestUrl =
    L"https://api.github.com/repos/Lemiort/Mechapunk/releases/latest";

// A URL as the wide string URLDownloadToFileW takes: the JSON's URLs are
// ASCII in practice, UTF-8 decoded all the same.
std::wstring ToWide(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        wide.data(), length);
    return wide;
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
    // thread that draws. S_OK or nothing: no network, no release or any
    // HTTP error are the same silent answer, logged once (decision 9).
    const HRESULT hr =
        URLDownloadToFileW(nullptr, kReleasesLatestUrl, jsonPath.c_str(), 0,
                           nullptr);
    if (hr != S_OK) {
        spdlog::info("Update check: no release known (download HRESULT "
                     "0x{:08X}).",
                     static_cast<unsigned long>(hr));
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
    if (URLDownloadToFileW(nullptr, ToWide(zipUrl).c_str(), zipPath.c_str(), 0,
                           nullptr) != S_OK ||
        URLDownloadToFileW(nullptr, ToWide(sha256Url).c_str(),
                           hashPath.c_str(), 0, nullptr) != S_OK) {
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

    // The staging (decision 10): the zip extracted into the staging
    // folder, then the marker and the apply script with the concrete
    // paths - the install folder read of the exe's own path.
    if (!StageUpdate(zipPath, updateDirectory / kUpdateStagingName,
                     InstallFolder(), updateDirectory / kUpdateMarkerName,
                     updateDirectory / kUpdateScriptName)) {
        spdlog::info("Update: staging failed.");
        return UpdateFlowState::Failed;
    }
    spdlog::info("Update: staged - it applies on the next start through "
                 "Mechapunk.bat.");
    return UpdateFlowState::Staged;
}

}  // namespace mechapunk
