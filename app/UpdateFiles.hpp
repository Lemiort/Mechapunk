#pragma once

// The update's files (task AJ5, decision 10): the hash check and the
// staging, header-only like UserData.hpp - the game reaches them through
// Updater.cpp and layout_tests reads them without linking it. Windows
// built-ins only (decision 11): bcrypt hashes the zip, the tar.exe Windows
// ships extracts it - a zip is a zip to bsdtar.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace mechapunk {

// The names the update folder's files carry (decision 10): the marker task
// AJ6's Mechapunk.bat looks for, the apply script the bat calls, the
// staging folder the zip lands in.
inline constexpr const char* kUpdateMarkerName = "pending";
inline constexpr const char* kUpdateScriptName = "apply-update.cmd";
inline constexpr const char* kUpdateStagingName = "staging";

// The SHA256 of a file as lower-case hex, nothing when the file cannot be
// read or the hash fails. bcrypt does the hashing (decision 11).
[[nodiscard]] inline std::optional<std::string> ComputeFileSha256(
        const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }

    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM,
                                    nullptr, 0) != 0) {
        return std::nullopt;
    }
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) == 0;

    // The zip is tens of megabytes; hashing it in chunks keeps the memory
    // flat whatever its size.
    std::vector<char> buffer(64 * 1024);
    while (ok) {
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = file.gcount();
        if (got <= 0) {
            break;
        }
        ok = BCryptHashData(hash,
                            reinterpret_cast<PUCHAR>(buffer.data()),
                            static_cast<ULONG>(got), 0) == 0;
    }

    // SHA256's digest is 32 bytes; mingw's bcrypt.h names no constant for
    // it, so the length stands here.
    std::array<std::uint8_t, 32> digest{};
    if (ok) {
        ok = BCryptFinishHash(hash, digest.data(),
                              static_cast<ULONG>(digest.size()), 0) == 0;
    }
    if (hash != nullptr) {
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!ok) {
        return std::nullopt;
    }

    static constexpr char kHex[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(digest.size() * 2);
    for (const std::uint8_t byte : digest) {
        hex.push_back(kHex[byte >> 4]);
        hex.push_back(kHex[byte & 0x0F]);
    }
    return hex;
}

// The hash word in a .sha256 file's text: the first 64-character hex word,
// lower-cased, wherever the file puts it. The publish script (task AJ7)
// writes the hex - bare, or sha256sum-style "hex  filename", or
// PowerShell's Algorithm/Hash lines all read the same.
[[nodiscard]] inline std::string ParseHashWord(std::string_view text) {
    auto isHex = [](char character) {
        return (character >= '0' && character <= '9') ||
               (character >= 'a' && character <= 'f') ||
               (character >= 'A' && character <= 'F');
    };
    std::size_t index = 0;
    while (index < text.size()) {
        while (index < text.size() &&
               std::isspace(static_cast<unsigned char>(text[index]))) {
            ++index;
        }
        const std::size_t start = index;
        while (index < text.size() &&
               !std::isspace(static_cast<unsigned char>(text[index]))) {
            ++index;
        }
        const std::string_view word = text.substr(start, index - start);
        if (word.size() == 64 &&
            std::all_of(word.begin(), word.end(), isHex)) {
            std::string lowered(word);
            std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                           [](char character) {
                               return static_cast<char>(
                                       std::tolower(static_cast<unsigned char>(character)));
                           });
            return lowered;
        }
    }
    return {};
}

// True when the zip's hash matches the .sha256 asset's (decision 10): a
// missing file, an unreadable hash or a mismatch all answer false, and the
// flow that asked deletes both files and logs.
[[nodiscard]] inline bool VerifyUpdateHash(
        const std::filesystem::path& zipPath,
        const std::filesystem::path& hashPath) {
    const std::optional<std::string> actual = ComputeFileSha256(zipPath);
    if (!actual) {
        return false;
    }
    std::ifstream hashFile(hashPath);
    const std::string text((std::istreambuf_iterator<char>(hashFile)),
                           std::istreambuf_iterator<char>());
    const std::string expected = ParseHashWord(text);
    return !expected.empty() && expected == *actual;
}

// The folder the game runs from: the exe's own folder. The apply script
// reads the install folder off it (decision 10).
[[nodiscard]] inline std::filesystem::path InstallFolder() {
    std::wstring buffer(MAX_PATH, L'\0');
    const DWORD length =
        GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size() - 1) {
        return std::filesystem::current_path();
    }
    buffer.resize(length);
    return std::filesystem::path(buffer).parent_path();
}

// Runs the tar.exe Windows ships with a wide command line, waiting for it:
// true when it exits 0. The wide line keeps a user folder whose name sits
// outside the ANSI code page readable - path::string() could not.
[[nodiscard]] inline bool RunTar(const std::wstring& arguments) {
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // Non-const: CreateProcessW takes a writable command line, even though
    // it does not write to it (C++17's data() on a non-const string).
    std::wstring commandLine = L"tar.exe " + arguments;
    if (CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE, 0,
                       nullptr, nullptr, &startup, &process)) {
        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD exitCode = 1;
        GetExitCodeProcess(process.hProcess, &exitCode);
        CloseHandle(process.hProcess);
        CloseHandle(process.hThread);
        return exitCode == 0;
    }
    return false;
}

// The staging (decision 10, task AJ5): the zip extracted into the staging
// folder - cleaned first, so an update stages over what an earlier attempt
// left - then the marker and the apply script with the concrete paths. The
// payload is the zip's one folder when it holds exactly one (the bundle's
// zip carries Mechapunk-<version>/ inside) and the staging folder itself
// when the zip is flat; the apply script mirrors that payload over the
// install folder when task AJ6's Mechapunk.bat calls it. False when the
// staging cannot be cleaned, tar fails or the marker or script cannot be
// written. The script's paths are written as text, so a user folder whose
// name sits outside the ANSI code page would read wrong there - the
// extraction itself stays wide throughout.
[[nodiscard]] inline bool StageUpdate(
        const std::filesystem::path& zipPath,
        const std::filesystem::path& stagingDir,
        const std::filesystem::path& installDir,
        const std::filesystem::path& markerPath,
        const std::filesystem::path& scriptPath) {
    std::error_code ec;
    std::filesystem::remove_all(stagingDir, ec);
    std::filesystem::create_directories(stagingDir, ec);
    if (ec) {
        return false;
    }

    if (!RunTar(std::format(L"-xf \"{}\" -C \"{}\"", zipPath.c_str(),
                            stagingDir.c_str()))) {
        return false;
    }

    // The zip's one folder is the payload when there is exactly one; the
    // staging folder itself is the payload when the zip is flat.
    std::filesystem::path payload = stagingDir;
    int folders = 0;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(stagingDir, ec)) {
        if (entry.is_directory()) {
            ++folders;
            payload = entry.path();
        }
    }
    if (folders != 1) {
        payload = stagingDir;
    }

    // The marker: task AJ6's Mechapunk.bat looks for it and calls the
    // apply script while it stands (decision 10).
    {
        std::ofstream marker(markerPath);
        if (!marker) {
            return false;
        }
        marker << "Mechapunk update staged; apply-update.cmd applies it.\n";
    }

    // The apply script (decision 10): mirror the payload over the install
    // folder, excluding the bat that ships with the bundle and never
    // changes, then clear the marker. robocopy answers 0-7 on success and
    // 8 and above on failure; a failed mirror keeps the marker so the next
    // start tries again.
    {
        std::ofstream script(scriptPath);
        if (!script) {
            return false;
        }
        script << "@echo off\r\n"
               << "robocopy \"" << payload.string() << "\" \""
               << installDir.string() << "\" /MIR /XF Mechapunk.bat"
               << " /NFL /NDL /NJH /NJS\r\n"
               << "if errorlevel 8 exit /b 1\r\n"
               << "del \"" << markerPath.string() << "\"\r\n"
               << "exit /b 0\r\n";
    }
    return true;
}

}  // namespace mechapunk
