#pragma once

// The update check (task AJ4): GitHub Releases is the game's update source
// (decision 1), and the check asks the repository's `releases/latest`
// endpoint whether a newer version stands than the compiled-in one. The
// comparison and the parse are header-inline so any test can read them;
// the check itself - the download, the log, the worker the menu starts -
// lives in Updater.cpp.

#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glaze/glaze.hpp>

namespace mechapunk {

// The version body: the release tags carry a leading 'v' (the publish
// script makes `v<version>` tags), the compiled-in version does not.
[[nodiscard]] inline std::string_view VersionBody(std::string_view version) {
    if (!version.empty() && (version.front() == 'v' || version.front() == 'V')) {
        version.remove_prefix(1);
    }
    return version;
}

// One dot-separated component: the digits it starts with. Empty components
// and components that start with something else count as 0 - versions are
// numbers and dots, and a stray component should not fail the comparison.
[[nodiscard]] inline std::int64_t VersionComponent(std::string_view part) {
    if (part.empty()) {
        return 0;
    }
    std::int64_t value = 0;
    std::from_chars(part.data(), part.data() + part.size(), value);
    return value;
}

// Compare two release versions component-wise: negative when the left is
// older, 0 when equal, positive when newer. Missing components count as
// 0, so "0.1" and "0.1.0" are equal, and the leading 'v' of a release tag
// is ignored.
[[nodiscard]] inline int CompareVersions(std::string_view left,
                                         std::string_view right) {
    const std::string_view lhs = VersionBody(left);
    const std::string_view rhs = VersionBody(right);
    std::size_t li = 0;
    std::size_t ri = 0;
    while (true) {
        const std::size_t le = lhs.find('.', li);
        const std::size_t re = rhs.find('.', ri);
        const std::int64_t lValue = VersionComponent(
            le == std::string_view::npos ? lhs.substr(li)
                                         : lhs.substr(li, le - li));
        const std::int64_t rValue = VersionComponent(
            re == std::string_view::npos ? rhs.substr(ri)
                                         : rhs.substr(ri, re - ri));
        if (lValue != rValue) {
            return lValue < rValue ? -1 : 1;
        }
        const bool lDone = le == std::string_view::npos;
        const bool rDone = re == std::string_view::npos;
        if (lDone && rDone) {
            return 0;
        }
        // An exhausted side stops advancing: its remaining components are
        // the empty ones that count as 0, not the last one read again.
        li = lDone ? lhs.size() : le + 1;
        ri = rDone ? rhs.size() : re + 1;
    }
}

// What the check decided for the menu: nothing answered - the check runs,
// failed, or found no release - the menu shows nothing; answered with an
// update, the menu says so (task AJ5 gives it the button that takes the
// update). The latestVersion is the release's version when there is one.
struct UpdateCheckResult {
    bool answered{false};
    bool updateAvailable{false};
    std::string latestVersion;
};

// What the check found in the release: the version to compare with the
// compiled-in one, and the zip asset's download URL (task AJ5 downloads
// it).
struct LatestRelease {
    std::string tagVersion;
    std::string zipUrl;
};

// The shape of the releases/latest JSON the check reads: the tag and the
// assets' names and URLs. GitHub's reply carries dozens of fields the
// check does not reflect - the read ignores unknown keys - and every
// field read is optional, so a reply without a tag or without a zip asset
// parses to nothing to offer rather than failing.
struct ReleaseAssetJson {
    std::optional<std::string> name;
    std::optional<std::string> browser_download_url;
};

struct ReleaseJson {
    std::optional<std::string> tag_name;
    std::vector<ReleaseAssetJson> assets;
};

// Parse the releases/latest JSON: the tag's version - the leading 'v'
// stripped - and the first .zip asset's download URL. Nothing when the
// JSON is malformed, carries no tag, or offers no zip: the check treats
// all of those as "no update known" (decision 9).
[[nodiscard]] inline std::optional<LatestRelease> ParseLatestRelease(
        std::string_view jsonText) {
    // glaze errors on unknown keys by default; GitHub's reply is full of
    // them, so the read must tolerate them. The options travel as the
    // read's template value, with a context beside the buffer.
    const std::string text(jsonText);
    ReleaseJson release;
    glz::context ctx{};
    if (glz::read<glz::opts{.error_on_unknown_keys = false}>(release, text,
                                                             ctx)) {
        return std::nullopt;
    }
    if (!release.tag_name) {
        return std::nullopt;
    }
    for (const ReleaseAssetJson& asset : release.assets) {
        if (asset.name && asset.browser_download_url &&
            asset.name->ends_with(".zip")) {
            LatestRelease parsed;
            parsed.tagVersion = std::string(VersionBody(*release.tag_name));
            parsed.zipUrl = *asset.browser_download_url;
            return parsed;
        }
    }
    return std::nullopt;
}

// The check itself (decision 9): downloads the releases/latest JSON into
// the update folder under the user data directory, parses it and compares
// the tag with the compiled-in version. Every failure - no network, no
// release, a parse error - logs through spdlog and leaves the result "no
// update known". The menu starts it on a worker when it appears, once per
// start, and never blocks on it. Defined in Updater.cpp: it needs the
// Windows download and the compiled-in version.
[[nodiscard]] UpdateCheckResult CheckLatestRelease();

}  // namespace mechapunk
