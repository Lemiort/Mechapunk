#pragma once

// Where the game keeps the files that belong to the player, not to the
// install (task AJ): the save, the UI inis and the log live in the user's
// data directory, so an update that replaces the install folder cannot touch
// a city. The startup and the building lab share this one header; Startup.hpp
// includes it, so the game's own files need no extra include. It is a header
// only because the building lab does not link Startup.cpp.

#include <cstdlib>
#include <filesystem>
#include <string>

namespace mechapunk {

// %LOCALAPPDATA%\Mechapunk on Windows, $HOME/Mechapunk elsewhere, the
// working directory only if even that is missing. Created on first use; a
// failed creation is left to the write that follows to report.
// REQ-232
[[nodiscard]] inline std::filesystem::path UserDataDirectory() {
#ifdef _WIN32
    const char* base = std::getenv("LOCALAPPDATA");
#else
    const char* base = std::getenv("HOME");
#endif
    std::filesystem::path dir = (base != nullptr && *base != '\0')
                                    ? std::filesystem::path(base) / "Mechapunk"
                                    : std::filesystem::current_path() /
                                          "Mechapunk";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

// The save under it: where the save lives unless --save names another.
[[nodiscard]] inline std::filesystem::path DefaultSavePath() {
    return UserDataDirectory() / "mechapunk-save.json";
}

// The player's graphics settings under it: what the Graphics Settings menu
// stores and loads - reflections, shadows, bloom and tone mapping - kept
// out of the install folder like the save and the log, so an update cannot
// touch them.
// REQ-264
[[nodiscard]] inline std::filesystem::path DefaultRenderSettingsPath() {
    return UserDataDirectory() / "render-settings.json";
}

// The game's log under it: main.cpp's rotating file sink writes here. The
// console dies with the window and the updater exe is silent by design
// (decision 14), so a file is the only trace an update's spawn or a failed
// session leaves after the fact.
[[nodiscard]] inline std::filesystem::path LogFilePath() {
    return UserDataDirectory() / "mechapunk.log";
}

// A file under it by name (the UI inis), as the path string ImGui's
// io.IniFilename takes.
[[nodiscard]] inline std::string UserDataFile(const std::string& name) {
    return (UserDataDirectory() / name).string();
}

}  // namespace mechapunk
