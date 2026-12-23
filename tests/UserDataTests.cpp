// Where the player's files live (task AJ): the data directory, the save's
// path and the log's path. The helpers are header-only, so layout_tests
// reads them without linking the game; the directory's creation is their own
// side effect and a failed one is left to the write that follows.

#include <gtest/gtest.h>

#include <filesystem>

#include "UserData.hpp"

using mechapunk::DefaultRenderSettingsPath;
using mechapunk::DefaultSavePath;
using mechapunk::LogFilePath;
using mechapunk::UserDataDirectory;

TEST(UserData, TheDirectoryEndsInMechapunk) {
    // %LOCALAPPDATA%\Mechapunk on Windows, $HOME/Mechapunk elsewhere, and
    // the working directory's Mechapunk as the last resort: whatever the
    // base was, the leaf holds.
    EXPECT_EQ(UserDataDirectory().filename(), "Mechapunk");
}

TEST(UserData, TheSaveAndTheLogLiveUnderIt) {
    const std::filesystem::path directory = UserDataDirectory();
    EXPECT_EQ(DefaultSavePath(), directory / "mechapunk-save.json");
    EXPECT_EQ(LogFilePath(), directory / "mechapunk.log");
}

TEST(UserData, TheRenderSettingsLiveUnderIt) {
    // REQ-264
    EXPECT_EQ(DefaultRenderSettingsPath(),
              UserDataDirectory() / "render-settings.json");
}
