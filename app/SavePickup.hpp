#pragma once

// The one-time move of the save from the working directory, next to the game,
// where it used to live, to the user data directory (UserData.hpp).

#include <filesystem>
#include <system_error>

#include <spdlog/spdlog.h>

namespace mechapunk {

// Moves `old` to `save` when nothing stands there yet: one source of truth
// beats two diverging copies. Renames when the file system allows, else copies
// and deletes, as the two folders may sit on different volumes. A failed move is
// logged and the game starts a new city, as for an unreadable save. Nothing
// moves for a new city, or when --save named the file.
// REQ-232
inline void PickUpOldSave(const std::filesystem::path& old, const std::filesystem::path& save, bool startNew,
                          bool saveGiven) {
    if (startNew || saveGiven || old == save || std::filesystem::exists(save) || !std::filesystem::exists(old)) {
        return;
    }
    std::error_code ec;
    std::filesystem::rename(old, save, ec);
    if (ec) {
        std::error_code copyError;
        std::filesystem::copy_file(old, save, {}, copyError);
        if (copyError) {
            spdlog::error("Cannot move {} to {}: {}; starting a new city.", old.string(), save.string(),
                          copyError.message());
            return;
        }
        std::error_code removeError;
        std::filesystem::remove(old, removeError);
        if (removeError) {
            spdlog::warn("Moved {} to {} but the working-directory copy stays: {}", old.string(), save.string(),
                         removeError.message());
            return;
        }
    }
    spdlog::info("Moved {} to {}.", old.string(), save.string());
}

}  // namespace mechapunk
