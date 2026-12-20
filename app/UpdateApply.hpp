#pragma once

// The update's mirror (decision 14): the work the old Mechapunk.bat handed
// to robocopy, in plain std::filesystem so layout_tests reads it on any
// platform. The staging payload lands over the install folder: every file
// the payload holds copies over, files it does not hold are deleted, and the
// updater's own running exe is left alone - it ships with the bundle and
// never self-updates, the old bat's /XF Mechapunk.bat role. The mirror runs
// from the updater exe only after the game has exited, so nothing of the
// install holds a file open while it runs.

#include <filesystem>
#include <string>
#include <system_error>

namespace mechapunk {

// The updater exe's name: the bundle ships it, the mirror skips it while it
// runs, and nothing else in the tree carries it.
inline constexpr const char* kUpdaterExeName = "mechapunk-update.exe";

// The payload inside the staging folder: its one folder when it holds
// exactly one (the bundle's zip carries Mechapunk-<version>/ inside) and the
// staging folder itself when the zip is flat.
[[nodiscard]] inline std::filesystem::path ResolvePayloadDir(
        const std::filesystem::path& stagingDir) {
    std::error_code ec;
    std::filesystem::path payload = stagingDir;
    int folders = 0;
    for (std::filesystem::directory_iterator begin(stagingDir, ec),
                                       end{};
         begin != end; begin.increment(ec)) {
        if (ec) {
            break;
        }
        if (begin->is_directory()) {
            ++folders;
            payload = begin->path();
        }
    }
    if (folders != 1) {
        payload = stagingDir;
    }
    return payload;
}

namespace detail {

// Copies every file under source over target, recursing into folders; the
// recursion walks one folder at a time, so each entry lands under target by
// its own name and the tree lands whole. False on the first failure.
[[nodiscard]] inline bool MirrorCopy(const std::filesystem::path& source,
                                     const std::filesystem::path& target,
                                     const std::string& skipName) {
    std::error_code ec;
    std::filesystem::directory_iterator begin(source, ec);
    if (ec) {
        return false;
    }
    for (std::filesystem::directory_iterator end{}; begin != end;
         begin.increment(ec)) {
        if (ec) {
            return false;
        }
        const std::filesystem::path entry = begin->path();
        const std::filesystem::path relative = entry.filename();
        if (std::filesystem::is_directory(entry, ec)) {
            if (ec) {
                return false;
            }
            if (!MirrorCopy(entry, target / relative, skipName)) {
                return false;
            }
            continue;
        }
        if (entry.filename() == skipName) {
            // The updater's own exe: it runs while the mirror runs.
            continue;
        }
        const std::filesystem::path destination = target / relative;
        std::filesystem::create_directories(destination.parent_path(), ec);
        if (ec) {
            return false;
        }
        std::filesystem::copy_file(entry, destination,
                                   std::filesystem::copy_options::overwrite_existing,
                                   ec);
        if (ec) {
            return false;
        }
    }
    return true;
}

// Deletes under target what source does not hold, recursing into folders
// and pruning the emptied ones; like the copy, one folder at a time. False
// on the first failure.
[[nodiscard]] inline bool MirrorPurge(const std::filesystem::path& source,
                                      const std::filesystem::path& target,
                                      const std::string& skipName) {
    std::error_code ec;
    std::filesystem::directory_iterator begin(target, ec);
    if (ec) {
        return ec == std::errc::no_such_file_or_directory;
    }
    for (std::filesystem::directory_iterator end{}; begin != end;
         begin.increment(ec)) {
        if (ec) {
            return false;
        }
        const std::filesystem::path entry = begin->path();
        const std::filesystem::path relative = entry.filename();
        if (std::filesystem::is_directory(entry, ec)) {
            if (ec) {
                return false;
            }
            if (!MirrorPurge(source / relative, entry, skipName)) {
                return false;
            }
            std::filesystem::remove(entry, ec);  // empties the folder
            continue;
        }
        if (entry.filename() == skipName) {
            continue;
        }
        if (!std::filesystem::exists(source / relative, ec)) {
            std::filesystem::remove(entry, ec);
            if (ec) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace detail

// Mirrors payload over installDir: copy what the payload holds, delete what
// it does not, leave skipName alone. False on the first failure - the caller
// keeps the marker standing so the next start tries again.
[[nodiscard]] inline bool MirrorStagingToInstall(
        const std::filesystem::path& payload,
        const std::filesystem::path& installDir,
        const std::string& skipName = kUpdaterExeName) {
    std::error_code ec;
    std::filesystem::create_directories(installDir, ec);
    if (ec) {
        return false;
    }
    if (!detail::MirrorCopy(payload, installDir, skipName)) {
        return false;
    }
    return detail::MirrorPurge(payload, installDir, skipName);
}

}  // namespace mechapunk
