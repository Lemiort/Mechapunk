// The menu's pure parts (task AJ3, decision 17): what the buttons do
// given the save's standing, what the save's version says, and what the
// New Game confirmation's answer decides.

#include <gtest/gtest.h>

#include "MainMenu.hpp"

using namespace mechapunk;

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
