// The update check itself (task AJ4) and the download's flow (task AJ5,
// reworked by decision 14, the download by decision 15): the downloads, the
// logs and the comparison the menu's workers call. The pure parts - the
// version comparison, the parse of the release JSON - are header-inline in
// Updater.hpp and the update's files in UpdateFiles.hpp; the download is
// libcurl, linked in-process (Schannel on Windows, the OS' own TLS), so no
// process is spawned. The one OS reading is Platform.hpp's ExeFolder - the
// install folder the update's files stand under (decision 20).

#include <curl/curl.h>
#include <spdlog/spdlog.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <stop_token>
#include <string>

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

// The library's one-time initialisation: libcurl wants it before the first
// easy handle, once for the whole process.
void InitCurlOnce() {
    static std::once_flag once;
    std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

// The download's sink: libcurl hands the body over in chunks and the file
// takes them; a write that fails stops the transfer (zero back).
std::size_t WriteToFile(char* data, std::size_t size, std::size_t nmemb,
                        void* user) {
    auto* file = static_cast<std::ofstream*>(user);
    file->write(data, static_cast<std::streamsize>(size * nmemb));
    if (!file) {
        return 0;
    }
    return size * nmemb;
}

// Asked by libcurl as the transfer goes and about once a second while it
// stalls: anything but zero abandons it. REQ-269
int StopTransfer(void* user, curl_off_t /*total*/, curl_off_t /*now*/,
                 curl_off_t /*uploadTotal*/, curl_off_t /*uploadNow*/) {
    return static_cast<const std::stop_token*>(user)->stop_requested() ? 1 : 0;
}

// Downloads url into destination with libcurl (decision 15): redirects
// followed (the API's asset links point at the download host), HTTP error
// statuses failed, a partial file removed on any failure. CURLE_OK when
// the whole file landed; the code the callers log - a 404 and a broken
// TLS look alike on the wire, and the log should tell them apart. A
// requested stop ends it as CURLE_ABORTED_BY_CALLBACK.
CURLcode DownloadFile(const std::string& url,
                      const std::filesystem::path& destination,
                      const std::stop_token& stop) {
    InitCurlOnce();
    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        return CURLE_FAILED_INIT;
    }
    std::ofstream file(destination, std::ios::binary);
    CURLcode code = CURLE_WRITE_ERROR;
    if (file) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        // GitHub's API refuses requests without a User-Agent with a 403,
        // and this libcurl build sends no default - the app names itself.
        curl_easy_setopt(curl, CURLOPT_USERAGENT,
                         "Mechapunk/" MECHAPUNK_RELEASE_VERSION);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &WriteToFile);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &file);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &StopTransfer);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stop);
        // A name lookup that hangs is left behind, not waited for.
        curl_easy_setopt(curl, CURLOPT_QUICK_EXIT, 1L);
        code = curl_easy_perform(curl);
        file.close();
        if (code == CURLE_OK && !file.good()) {
            code = CURLE_WRITE_ERROR;
        }
    }
    // What the server answered, for the failure's log line: libcurl's
    // error string alone cannot tell a 404 from a 403 from a 400.
    long httpCode = 0;
    if (code != CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    }
    curl_easy_cleanup(curl);
    if (code != CURLE_OK) {
        spdlog::warn("Download failed ({}): {} - the server answered {}.",
                     url, curl_easy_strerror(code), httpCode);
        std::error_code ec;
        std::filesystem::remove(destination, ec);
    }
    return code;
}

}  // namespace

// REQ-235
UpdateCheckResult CheckLatestRelease(std::stop_token stop) {
    UpdateCheckResult result;

    // The JSON lands in this install's update folder (decision 20): the
    // install folder's own key under the user data directory, so every
    // install checks and stages by itself and two installs never share the
    // update's files. The shared layout's leftovers - one install's marker,
    // staging, zips and hash dump beside every other install's - are swept
    // from the root once, best effort.
    const std::filesystem::path updateRoot = UserDataDirectory() / "update";
    const std::filesystem::path updateDirectory =
        UpdateDirectoryFor(UserDataDirectory(), ExeFolder());
    std::error_code ec;
    std::filesystem::create_directories(updateDirectory, ec);
    SweepOldUpdateLayout(updateRoot);
    const std::filesystem::path jsonPath = updateDirectory / "latest.json";

    // The download blocks - it runs on the menu's worker, never on the
    // thread that draws. No network, no release (the endpoint answers 404
    // while the repository holds none) or any HTTP error: the same silent
    // answer, logged once (decision 9).
    const CURLcode checkCode = DownloadFile(kReleasesLatestUrl, jsonPath, stop);
    if (checkCode != CURLE_OK) {
        spdlog::info("Update check: no release known (the download failed: {}).",
                     curl_easy_strerror(checkCode));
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

// REQ-236
UpdateFlowState DownloadAndStageUpdate(const std::string& zipUrl,
                                       const std::string& sha256Url,
                                       std::stop_token stop) {
    // This install's update folder (decision 20): the check made it stand
    // moments ago, and the zip, its hash, the staging and the marker all
    // live under it - the install's own, keyed by its folder.
    const std::filesystem::path updateDirectory =
        UpdateDirectoryFor(UserDataDirectory(), ExeFolder());
    std::error_code ec;
    std::filesystem::create_directories(updateDirectory, ec);

    // The download (decision 10): the zip and its .sha256 asset into the
    // update folder, under the names the release serves them by.
    const std::string zipName = AssetFileName(zipUrl);
    const std::filesystem::path zipPath = updateDirectory / zipName;
    const std::filesystem::path hashPath = updateDirectory / (zipName + ".sha256");
    const CURLcode zipCode = DownloadFile(zipUrl, zipPath, stop);
    if (zipCode != CURLE_OK) {
        spdlog::info("Update: download failed ({}: {}).", zipUrl,
                     curl_easy_strerror(zipCode));
        return UpdateFlowState::Failed;
    }
    const CURLcode hashCode = DownloadFile(sha256Url, hashPath, stop);
    if (hashCode != CURLE_OK) {
        spdlog::info("Update: download failed ({}: {}).", sha256Url,
                     curl_easy_strerror(hashCode));
        // The zip without its hash is of no use to a later attempt.
        std::filesystem::remove(zipPath, ec);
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
    // The zip and its .sha256 go once the staging stands (decision 20):
    // the apply mirrors from the staging, never from the zip, so they are
    // dead weight from now on - and the user data directory must not grow
    // an update's worth per version. Best effort: a leftover zip only costs
    // its disk, a re-staging of the same version overwrites it, and the
    // staged update never waits on it.
    std::filesystem::remove(zipPath, ec);
    std::filesystem::remove(hashPath, ec);
    spdlog::info("Update: staged - the updater applies it when the game "
                 "closes.");
    return UpdateFlowState::Staged;
}

}  // namespace mechapunk
