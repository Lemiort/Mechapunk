#pragma once

// The update's mirror (decision 14) and the updater's own replacement
// (decision 16), in plain std::filesystem so layout_tests reads them on any
// platform. The staging payload lands over the install folder: every file
// the payload holds copies over, files it does not hold are deleted; the
// mirror skips the updater's own exe - the old bat's /XF role - because a
// running exe cannot be overwritten, and ReplaceOwnUpdater replaces it
// after the mirror instead. The mirror runs from the updater exe only after
// the game has exited, so nothing of the install holds a file open while
// it runs.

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

// The updater's own replacement (decision 16): the mirror skips the
// updater's exe because a running exe cannot be overwritten - Windows
// answers a sharing violation on writes to the image file, POSIX ETXTBSY -
// but it can be renamed and deleted: Windows holds the image with
// share-delete, POSIX detaches the inode. So the payload's updater lands
// by renaming the running exe aside, copying the new one over its path and
// removing the old; the process exits from the renamed image. A payload
// without an updater leaves the installed one alone. Any failure renames
// the old back - the install folder never loses its updater - and answers
// false: the marker stands and the next clean exit tries again.
[[nodiscard]] inline bool ReplaceOwnUpdater(
        const std::filesystem::path& payload,
        const std::filesystem::path& installDir) {
    const std::filesystem::path source = payload / kUpdaterExeName;
    std::error_code ec;
    if (!std::filesystem::exists(source, ec)) {
        return true;
    }
    const std::filesystem::path installed = installDir / kUpdaterExeName;
    const std::filesystem::path aside =
        installDir / (std::string(kUpdaterExeName) + ".old");
    const bool hadInstalled = std::filesystem::exists(installed, ec);
    if (hadInstalled) {
        // A leftover aside from an earlier attempt must not block the rename.
        std::filesystem::remove(aside, ec);
        std::filesystem::rename(installed, aside, ec);
        if (ec) {
            return false;
        }
    }
    std::filesystem::copy_file(
            source, installed,
            std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        if (hadInstalled) {
            // The old exe comes back: the install folder keeps its updater.
            std::filesystem::rename(aside, installed, ec);
        } else {
            std::filesystem::remove(installed, ec);  // a partial copy
        }
        return false;
    }
    // The old image goes: delete-pending on Windows - the file leaves the
    // directory when this process exits - unlinked on POSIX. Should
    // something hold it, the next mirror's purge takes it: the payload does
    // not hold it and its name is not the skip name.
    std::filesystem::remove(aside, ec);
    return true;
}

}  // namespace mechapunk
