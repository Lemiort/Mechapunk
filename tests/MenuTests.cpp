// The menu's pure parts (task AJ3): what the buttons do given whether a
// save is available, and what the New Game confirmation's answer decides.

#include <gtest/gtest.h>

#include "MainMenu.hpp"

using namespace mechapunk;

TEST(MenuLayout, ASaveMakesContinueLiveAndNewGameAsk) {
    const MenuLayout withSave = MenuLayoutFor(true);
    EXPECT_TRUE(withSave.canContinue);
    EXPECT_TRUE(withSave.confirmNewGame);

    const MenuLayout withoutSave = MenuLayoutFor(false);
    EXPECT_FALSE(withoutSave.canContinue);
    EXPECT_FALSE(withoutSave.confirmNewGame);
}

TEST(NewGameOutcome, TheAnswersDecide) {
    EXPECT_TRUE(NewGameOutcomeFor(true) == NewGameOutcome::Start);
    EXPECT_TRUE(NewGameOutcomeFor(false) == NewGameOutcome::Cancel);
}
