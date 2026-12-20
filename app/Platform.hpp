#pragma once

// The game's two platform lines (decision 14): the folder its own exe runs
// from, and the detached spawn of a process. Everything else in the app is
// plain C++; these two need the OS - Windows on the bundle, the POSIX branch
// so the tree builds anywhere - and nothing else in the game reads an exe
// path or spawns a process.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
// minwindef.h defines the 16-bit era `near` and `far` as empty macros with
// no guard; the game's code uses `near` as a name, so they go again here.
#undef near
#undef far
#else
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace mechapunk {

// The folder the game runs from: its own exe's folder. The working-directory
// guard in main reads it when the working directory holds no assets.
[[nodiscard]] inline std::filesystem::path ExeFolder() {
#ifdef _WIN32
    std::wstring buffer(MAX_PATH, L'\0');
    const DWORD length =
        GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size() - 1) {
        return std::filesystem::current_path();
    }
    buffer.resize(length);
    return std::filesystem::path(buffer).parent_path();
#else
    std::error_code ec;
    const std::filesystem::path link =
        std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) {
        return std::filesystem::current_path();
    }
    return link.parent_path();
#endif
}

// The command line as one narrow string: the exe and every argument quoted,
// the shape both spawn paths read. The arguments are narrow strings as they
// come from path::string(); on Windows the command line widens them through
// the ANSI code page, the same reading the old apply script's text had.
[[nodiscard]] inline std::string BuildCommandLine(
        const std::filesystem::path& exePath,
        const std::vector<std::string>& arguments) {
    std::string commandLine = "\"" + exePath.string() + "\"";
    for (const std::string& argument : arguments) {
        commandLine += " \"" + argument + "\"";
    }
    return commandLine;
}

#ifdef _WIN32
// The command line widened through the ANSI code page.
[[nodiscard]] inline std::wstring WidenCommandLine(const std::string& text) {
    const int width = MultiByteToWideChar(CP_ACP, 0, text.c_str(),
                                          static_cast<int>(text.size()),
                                          nullptr, 0);
    if (width <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(width), L'\0');
    MultiByteToWideChar(CP_ACP, 0, text.c_str(), static_cast<int>(text.size()),
                        wide.data(), width);
    return wide;
}

#endif

// The arguments as the POSIX argv wants them: the exe first, a null last.
[[nodiscard]] inline std::vector<char*> BuildArgv(
        const std::filesystem::path& exePath,
        const std::vector<std::string>& arguments) {
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 2);
    argv.push_back(const_cast<char*>(exePath.string().c_str()));
    for (const std::string& argument : arguments) {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);
    return argv;
}

// Spawns exePath detached with the arguments and returns at once: the
// updater exe applies the staged update while the game exits (decision 14).
// True when the spawn started.
[[nodiscard]] inline bool SpawnDetached(const std::filesystem::path& exePath,
                                        const std::vector<std::string>& arguments) {
#ifdef _WIN32
    const std::wstring wide = WidenCommandLine(BuildCommandLine(exePath, arguments));
    if (wide.empty()) {
        return false;
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // Non-const: CreateProcessW takes a writable command line.
    if (!CreateProcessW(nullptr, const_cast<LPWSTR>(wide.c_str()), nullptr,
                        nullptr, FALSE, DETACHED_PROCESS | CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process)) {
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
#else
    std::vector<char*> argv = BuildArgv(exePath, arguments);
    const pid_t pid = fork();
    if (pid < 0) {
        return false;
    }
    if (pid == 0) {
        setsid();
        execvp(exePath.string().c_str(), argv.data());
        _exit(127);
    }
    return true;
#endif
}

// Runs exePath with the arguments and waits for it: true when it exits 0.
// The download reads it - curl, the OS' own, on both platforms (decision
// 14) - and the wait is the whole point: the flow asks for the file before
// it reads it.
[[nodiscard]] inline bool RunProcessSync(const std::filesystem::path& exePath,
                                         const std::vector<std::string>& arguments) {
#ifdef _WIN32
    const std::wstring wide = WidenCommandLine(BuildCommandLine(exePath, arguments));
    if (wide.empty()) {
        return false;
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // Non-const: CreateProcessW takes a writable command line.
    if (!CreateProcessW(nullptr, const_cast<LPWSTR>(wide.c_str()), nullptr,
                        nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                        &startup, &process)) {
        return false;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    return exitCode == 0;
#else
    std::vector<char*> argv = BuildArgv(exePath, arguments);
    const pid_t pid = fork();
    if (pid < 0) {
        return false;
    }
    if (pid == 0) {
        execvp(exePath.string().c_str(), argv.data());
        _exit(127);
    }
    int status = 1;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

// The running process's own id: the updater exe waits for it to exit before
// the mirror runs (decision 14), so the install folder holds no open file.
[[nodiscard]] inline std::uint64_t CurrentProcessId() {
#ifdef _WIN32
    return static_cast<std::uint64_t>(GetCurrentProcessId());
#else
    return static_cast<std::uint64_t>(getpid());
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

}  // namespace mechapunk
