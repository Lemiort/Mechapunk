// The tiny updater exe (decision 14): the update's last step, like other
// games' updaters, and the updater kit's whole program. The game spawns it
// detached at clean exit when the marker stands, passing its paths plus the
// game's process id in argv; it waits for that process to exit - so the
// mirror never runs while the game still holds a file of the install folder
// open - then mirrors the staging payload over the install folder (skipping
// its own running exe), replaces its own exe with the payload's (decision
// 16), cleans the staging folder it no longer needs and clears the marker.
// The apply retries (decision 18): a transient
// lock clears in seconds, and on any failure after its attempts it exits
// without clearing - the marker stands and the next clean exit tries again.
// The kit lifts into another game as it stands (README.md beside this file):
// the argv contract below is the whole interface, the own-exe name comes
// from the process, and nothing here reads the host game's code or names.
// No logging - a tiny exe with no dependencies; the game's log says what it
// spawned.

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include "Process.hpp"
#include "UpdateApply.hpp"

// REQ-237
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
    updater::WaitForProcessExit(gamePid);

    // The own exe's name: the name the mirror leaves alone and the
    // replacement replaces, read from the process; argv[0] - which the
    // spawn carries as the exe's own path - when the OS reading fails.
    std::filesystem::path own = updater::OwnExePath();
    if (own.empty() && argc > 0 && argv[0] != nullptr) {
        own = std::filesystem::path(argv[0]);
    }
    const std::string ownName = own.filename().string();

    const std::filesystem::path payload =
        updater::ResolvePayloadDir(staging);
    // The apply - the mirror, then the self-replacement (decision 16, which
    // lands the payload's updater over the running exe's path) - under
    // decision 18's retry: a transient lock, an AV scan holding a freshly
    // extracted file, costs an attempt and a pause instead of the whole
    // apply. Repeating is safe - the mirror copies over and purges, and a
    // failed replacement renames the old exe back - so every attempt starts
    // from a whole install, and the marker clears only when an attempt
    // lands whole.
    const bool applied = updater::ApplyWithRetry(
        [&] {
            return updater::MirrorStagingToInstall(payload, install, ownName) &&
                   updater::ReplaceOwnUpdater(payload, install, ownName);
        },
        updater::kApplyAttempts, updater::kApplyRetryDelay);
    if (!applied) {
        return 1;
    }
    // The cleanup (decision 20's contract): the staging folder goes once
    // the apply lands - the install folder is the source of truth from now
    // on, and the host's user data directory must not keep an update's
    // worth of extracted payload. Best effort, as RemoveStaging answers.
    updater::RemoveStaging(staging);
    std::error_code ec;
    std::filesystem::remove(marker, ec);
    return 0;
}