// The menu's pure parts (task AJ3, decision 17): what the buttons do
// given the save's standing, what the save's version says, what the
// New Game confirmation's answer decides, and the options the city that
// follows the menu starts with (REQ-269).

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "MainMenu.hpp"
#include "Startup.hpp"
#include "Version.hpp"

using namespace mechapunk;

// The menu's corner and the City window both show this text.
// REQ-233
TEST(Version, TheTextNamesTheGameAndItsRelease) {
    const std::string text = kVersionText;
    EXPECT_EQ(text, std::string{"Mechapunk "} + MECHAPUNK_RELEASE_VERSION);
    // A release is numbers and dots: an unset version would show here.
    const std::string version = text.substr(std::string{"Mechapunk "}.size());
    ASSERT_FALSE(version.empty());
    EXPECT_EQ(version.find_first_not_of("0123456789."), std::string::npos) << version;
    EXPECT_EQ(std::ranges::count(version, '.'), 2) << version;
}

// REQ-234
TEST(MenuLayout, ASaveMakesContinueLiveAndNewGameAsk) {
    const MenuLayout withSave = MenuLayoutFor(SaveState::Readable);
    EXPECT_TRUE(withSave.canContinue);
    EXPECT_TRUE(withSave.confirmNewGame);

    // A stale save stands too: Continue is live - its click warns - and
    // New Game still asks.
    const MenuLayout staleSave = MenuLayoutFor(SaveState::Stale);
    EXPECT_TRUE(staleSave.canContinue);
    EXPECT_TRUE(staleSave.confirmNewGame);

    const MenuLayout withoutSave = MenuLayoutFor(SaveState::None);
    EXPECT_FALSE(withoutSave.canContinue);
    EXPECT_FALSE(withoutSave.confirmNewGame);
}

// REQ-240
TEST(SaveStateFor, TheVersionsVerdict) {
    // No version read - no save, or one whose head cannot be read -
    // leaves the boot to refuse the file.
    EXPECT_TRUE(SaveStateFor(std::nullopt, 83, 83) == SaveState::Readable);
    // Inside the window reads, at both ends.
    EXPECT_TRUE(SaveStateFor(83, 83, 84) == SaveState::Readable);
    EXPECT_TRUE(SaveStateFor(84, 83, 84) == SaveState::Readable);
    // Outside it is stale, older or newer alike.
    EXPECT_TRUE(SaveStateFor(82, 83, 84) == SaveState::Stale);
    EXPECT_TRUE(SaveStateFor(85, 83, 84) == SaveState::Stale);
}

// REQ-234
TEST(NewGameOutcome, TheAnswersDecide) {
    EXPECT_TRUE(NewGameOutcomeFor(true) == NewGameOutcome::Start);
    EXPECT_TRUE(NewGameOutcomeFor(false) == NewGameOutcome::Cancel);
}

// REQ-269
TEST(SessionOptions, ContinueLoadsTheSaveWhateverStartedTheRun) {
    // Launched with --new, or a new game before this visit to the menu:
    // Continue must not generate another city over the save.
    Options launch;
    launch.startNew = true;
    EXPECT_FALSE(SessionOptions(launch, {.proceed = true, .startNew = false})
                     .startNew);
    launch.startNew = false;
    EXPECT_FALSE(SessionOptions(launch, {.proceed = true, .startNew = false})
                     .startNew);
    EXPECT_TRUE(SessionOptions(launch, {.proceed = true, .startNew = true})
                    .startNew);
}

// REQ-269
TEST(SessionOptions, WhatTheLaunchAskedOfItsFirstCityIsNotRepeated) {
    Options launch;
    launch.follow = 12;
    launch.lookAt = {{.minuteOfDay = 720.0}};
    launch.cameraPose = CameraPose{.x = 1.0F};
    const Options session =
        SessionOptions(launch, {.proceed = true, .startNew = false});
    EXPECT_EQ(session.follow, 0U);
    EXPECT_TRUE(session.lookAt.empty());
    EXPECT_FALSE(session.cameraPose.has_value());
}

// REQ-269
TEST(SessionOptions, TheSaveAndTheCitysSettingsStay) {
    Options launch;
    launch.savePath = "elsewhere.json";
    launch.saveGiven = true;
    launch.seed = 5;
    launch.robots = 2000;
    launch.robotsGiven = true;
    launch.planMetro = true;
    launch.town = false;
    for (const bool startNew : {false, true}) {
        const Options session =
            SessionOptions(launch, {.proceed = true, .startNew = startNew});
        EXPECT_EQ(session.savePath, launch.savePath);
        EXPECT_TRUE(session.saveGiven);
        EXPECT_EQ(session.seed, 5U);
        EXPECT_EQ(session.robots, 2000U);
        EXPECT_TRUE(session.robotsGiven);
        EXPECT_TRUE(session.planMetro);
        EXPECT_FALSE(session.town);
    }
}
