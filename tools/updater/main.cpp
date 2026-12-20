// The tiny updater exe (decision 14): the update's last step, like other
// games' updaters. The game spawns it detached at clean exit when the marker
// stands under %LOCALAPPDATA%\Mechapunk\update, passing its paths plus the
// game's process id in argv; it waits for that process to exit - so the
// mirror never runs while the game still holds a file of the install folder
// open - then mirrors the staging payload over the install folder (skipping
// its own running exe), replaces its own exe with the payload's (decision
// 16) and clears the marker. On any failure it exits without clearing: the
// marker stands and the next clean exit tries again.
// No logging - a tiny exe with no dependencies; the game's log says what it
// spawned. Platform.hpp carries the process line, the one OS reading here.

#include <cstdlib>
#include <filesystem>
#include <string_view>

#include "Platform.hpp"
#include "UpdateApply.hpp"

int main(int argc, char** argv) {
    // argv: --staging <dir> --install <dir> --marker <file> --pid <id>.
    std::filesystem::path staging;
    std::filesystem::path install;
    std::filesystem::path marker;
    std::uint64_t gamePid = 0;
    for (int index = 1; index + 1 < argc; index += 2) {
        const std::string_view flag = argv[index];
        const std::filesystem::path value(argv[index + 1]);
        if (flag == "--staging") {
            staging = value;
        } else if (flag == "--install") {
            install = value;
        } else if (flag == "--marker") {
            marker = value;
        } else if (flag == "--pid") {
            gamePid = std::strtoull(argv[index + 1], nullptr, 10);
        } else {
            return 1;
        }
    }
    if (staging.empty() || install.empty() || marker.empty() ||
        gamePid == 0) {
        return 1;
    }

    // The wait: the game spawns the updater at its last clean moment, so
    // the process exits within milliseconds; a gone pid holds no install
    // file open, which is when the mirror is safe.
    mechapunk::WaitForProcessExit(gamePid);

    const std::filesystem::path payload =
        mechapunk::ResolvePayloadDir(staging);
    if (!mechapunk::MirrorStagingToInstall(payload, install)) {
        return 1;
    }
    // Decision 16: the mirror skips the updater's own exe - a running exe
    // cannot be overwritten - so the updater replaces itself now: the
    // running exe goes aside by rename, the payload's lands over its path,
    // the old is removed. A failure leaves the old in place, the marker
    // stands and the next clean exit tries again.
    if (!mechapunk::ReplaceOwnUpdater(payload, install)) {
        return 1;
    }
    std::error_code ec;
    std::filesystem::remove(marker, ec);
    return 0;
}
