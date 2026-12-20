// The update check itself (task AJ4): the download, the log and the
// comparison the menu's worker calls once per start. The pure parts - the
// version comparison and the parse of the release JSON - are header-inline
// in Updater.hpp; this file is the part that needs Windows.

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
    // wins when it is newer, and the menu shows nothing otherwise.
    result.answered = true;
    result.latestVersion = release->tagVersion;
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

}  // namespace mechapunk
