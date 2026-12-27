// The one-time move of the old save (SavePickup.hpp), in a temporary folder.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "SavePickup.hpp"

namespace fs = std::filesystem;
using mechapunk::PickUpOldSave;

namespace {

class SavePickup : public testing::Test {
protected:
    void SetUp() override {
        folder_ = fs::temp_directory_path() /
                  (std::string{"mechapunk-pickup-"} + testing::UnitTest::GetInstance()->current_test_info()->name());
        fs::remove_all(folder_);
        fs::create_directories(folder_ / "data");
        old_ = folder_ / "mechapunk-save.json";
        save_ = folder_ / "data" / "mechapunk-save.json";
        Write(old_, "old city");
    }
    void TearDown() override { fs::remove_all(folder_); }

    static void Write(const fs::path& path, const std::string& text) { std::ofstream{path} << text; }
    static std::string Read(const fs::path& path) {
        std::ifstream file{path};
        return {std::istreambuf_iterator<char>{file}, {}};
    }

    fs::path folder_;
    fs::path old_;
    fs::path save_;
};

}  // namespace

// REQ-232
TEST_F(SavePickup, TheOldSaveMovesOnce) {
    PickUpOldSave(old_, save_, false, false);
    EXPECT_FALSE(fs::exists(old_));
    EXPECT_EQ(Read(save_), "old city");
    // An old save that turns up later never replaces the player's city.
    Write(old_, "another city");
    PickUpOldSave(old_, save_, false, false);
    EXPECT_EQ(Read(save_), "old city");
    EXPECT_EQ(Read(old_), "another city");
}

// REQ-232
TEST_F(SavePickup, ANewCityOrANamedSaveLeavesTheOldSaveAlone) {
    PickUpOldSave(old_, save_, true, false);
    PickUpOldSave(old_, save_, false, true);
    EXPECT_FALSE(fs::exists(save_));
    EXPECT_EQ(Read(old_), "old city");
}
