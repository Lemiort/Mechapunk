#pragma once

// The updater kit's one OS reading: the wait for the host process to exit,
// and the running exe's own path - the name the mirror leaves alone and the
// replacement replaces. A Windows branch and a POSIX branch, as the game's
// Platform.hpp carries its spawn line; nothing else in the kit touches the
// OS, so the kit lifts into another game as it stands (README.md beside
// this file).

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace updater {

// The running exe's own path. Empty when the OS reading fails; the caller
// falls back to argv[0], which the spawn carries.
[[nodiscard]] inline std::filesystem::path OwnExePath() {
#ifdef _WIN32
    std::wstring buffer(MAX_PATH, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                            static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size() - 1) {
        return {};
    }
    buffer.resize(length);
    return std::filesystem::path(buffer);
#else
    std::error_code ec;
    const std::filesystem::path link =
        std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) {
        return {};
    }
    return link;
#endif
}

// Waits until the process with the id is gone: a gone process holds no file
// of the install folder open, which is when the mirror is safe.
inline void WaitForProcessExit(std::uint64_t processId) {
#ifdef _WIN32
    // The SDK's PROCESS_SYNCHRONIZE constant (0x001F0001) this toolchain's
    // winnt.h omits; the wait needs the standard rights plus SYNCHRONIZE,
    // which is what that value carries.
    constexpr DWORD kProcessSynchronize = STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE;
    const HANDLE handle = OpenProcess(kProcessSynchronize, FALSE,
                                      static_cast<DWORD>(processId));
    if (handle == nullptr) {
        // Already gone, or out of reach: nothing to wait for.
        return;
    }
    WaitForSingleObject(handle, INFINITE);
    CloseHandle(handle);
#else
    while (kill(static_cast<pid_t>(processId), 0) == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
#endif
}

}  // namespace updater