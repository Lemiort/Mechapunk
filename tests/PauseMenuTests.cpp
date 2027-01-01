// The pause menu's pure parts (specs/002-pause-settings-screens,
// data-model.md "Pause state"): every transition between play, the pause
// menu and its settings screen, the pause restored on the way out, the exit
// that stays when the city's save fails, and what Esc clears before the menu
// opens. The drawing and the input blocking are verified by build plus the
// user in the game (quickstart.md), not here.
// REQ-268

#include <gtest/gtest.h>

#include <vector>

#include "PauseMenu.hpp"

using namespace mechapunk;

// REQ-268
TEST(PauseMenuState, StartsClosed) {
    const PauseMenu menu;
    EXPECT_EQ(menu.Screen(), MenuScreen::Closed);
    EXPECT_FALSE(menu.IsOpen());
    EXPECT_TRUE(menu.Error().empty());
}

// REQ-268
TEST(PauseMenuState, ClosingGivesBackThePauseFromBeforeItOpened) {
    for (const bool wasPaused : {false, true}) {
        PauseMenu menu;
        menu.Open(wasPaused);
        EXPECT_EQ(menu.Screen(), MenuScreen::Pause);
        EXPECT_TRUE(menu.IsOpen());
        EXPECT_EQ(menu.Close(), wasPaused);
        EXPECT_EQ(menu.Screen(), MenuScreen::Closed);
    }
}

// REQ-268
TEST(PauseMenuState, TheSecondVisitRemembersItsOwnPause) {
    PauseMenu menu;
    menu.Open(true);
    EXPECT_TRUE(menu.Close());
    menu.Open(false);
    EXPECT_FALSE(menu.Close());
}

// REQ-268
TEST(PauseMenuState, SettingsReturnsToThePauseMenu) {
    PauseMenu menu;
    menu.Open(false);
    menu.OpenSettings();
    EXPECT_EQ(menu.Screen(), MenuScreen::Settings);
    EXPECT_TRUE(menu.IsOpen());
    menu.CloseSettings();
    EXPECT_EQ(menu.Screen(), MenuScreen::Pause);
    // The visit to the settings, where the city is paused, does not become
    // the pause to go back to.
    EXPECT_FALSE(menu.Close());
}

// REQ-268
TEST(PauseMenuState, AnExitIsTakenOnce) {
    // REQ-269: each exit leaves for the place it names.
    for (const GameOutcome target :
         {GameOutcome::MainMenu, GameOutcome::Desktop}) {
        PauseMenu menu;
        menu.Open(false);
        EXPECT_FALSE(menu.TakeExit().has_value());
        menu.RequestExit(target);
        EXPECT_TRUE(menu.TakeExit() == target);
        EXPECT_FALSE(menu.TakeExit().has_value());
    }
}

// REQ-268
TEST(PauseMenuState, AFailedSaveStaysInTheMenuWithTheError) {
    PauseMenu menu;
    menu.Open(false);
    menu.RequestExit(GameOutcome::MainMenu);
    ASSERT_TRUE(menu.TakeExit().has_value());
    menu.ExitFailed("no space");
    EXPECT_EQ(menu.Screen(), MenuScreen::Pause);
    EXPECT_EQ(menu.Error(), "no space");
    // Nothing leaves on its own afterwards; the player can try again.
    EXPECT_FALSE(menu.TakeExit().has_value());
    menu.RequestExit(GameOutcome::Desktop);
    EXPECT_TRUE(menu.TakeExit() == GameOutcome::Desktop);
}

// REQ-268
TEST(PauseMenuState, LeavingThePauseMenuClearsTheError) {
    PauseMenu menu;
    menu.Open(false);
    menu.ExitFailed("no space");
    menu.OpenSettings();
    EXPECT_TRUE(menu.Error().empty());
    menu.CloseSettings();
    menu.ExitFailed("no space");
    // The city plays on as it did before the menu opened.
    EXPECT_FALSE(menu.Close());
    EXPECT_TRUE(menu.Error().empty());
}

namespace {

// A selection for each field that shows something, that field alone set.
std::vector<Selection> OneOfEach() {
    const sim::EntityId id{7};
    return {{.building = id}, {.room = id}, {.robot = id},
            {.organization = id}, {.gang = id}, {.project = id},
            {.line = 0}, {.station = 0}, {.line = 0, .train = 0, .car = 1}};
}

}  // namespace

// REQ-268
TEST(EscSelection, EveryFieldAloneCountsAsSelected) {
    EXPECT_FALSE(AnythingSelected({}));
    // A floor without its building shows nothing.
    EXPECT_FALSE(AnythingSelected({.floor = 3}));
    for (const Selection& selection : OneOfEach()) {
        EXPECT_TRUE(AnythingSelected(selection));
    }
}

// REQ-268
TEST(EscSelection, OneStepClearsAnyFieldAlone) {
    for (const Selection& selection : OneOfEach()) {
        EXPECT_FALSE(AnythingSelected(SteppedBack(selection)));
    }
}

// REQ-268
TEST(EscSelection, TheRoomOrRobotGoesBeforeItsBuilding) {
    const sim::EntityId building{7};
    const Selection inside{.building = building,
                           .floor = 2,
                           .room = sim::EntityId{8},
                           .robot = sim::EntityId{9}};
    const Selection first = SteppedBack(inside);
    EXPECT_FALSE(first.room.IsValid());
    EXPECT_FALSE(first.robot.IsValid());
    // The building stays open on the floor being looked at.
    EXPECT_EQ(first.building, building);
    EXPECT_EQ(first.floor, 2U);
    EXPECT_FALSE(AnythingSelected(SteppedBack(first)));
}

// REQ-357
TEST(EscSelection, TheBoxGoesBeforeItsBuilding) {
    const Selection inside{.building = sim::EntityId{7}, .floor = 2, .box = BoxId{.place = sim::EntityId{8}, .kind = sim::ItemKind::Snack, .number = 3}};
    const Selection first = SteppedBack(inside);
    EXPECT_FALSE(first.box);
    EXPECT_EQ(first.building, inside.building);
    EXPECT_EQ(first.floor, 2U);
}

// REQ-344
TEST(EscSelection, TheTrainGoesBeforeItsStation) {
    Selection inside = SelectionOf(TrainCar{.line = kIntercityLine, .train = 1, .car = 2});
    inside.building = sim::EntityId{7};
    const Selection first = SteppedBack(inside);
    EXPECT_FALSE(SelectedCar(first));
    EXPECT_EQ(first.building, inside.building);
    EXPECT_FALSE(AnythingSelected(SteppedBack(first)));
}
