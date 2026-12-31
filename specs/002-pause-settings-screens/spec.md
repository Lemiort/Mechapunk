# Feature Specification: Pause Menu and Full-Screen Settings

**Feature Branch**: `002-pause-settings-screens`

**Created**: 2026-12-23

**Status**: Implemented

**Input**: User description: "Pause menu and full-screen settings. Supersedes the floating Graphics Settings window of specs/001-graphics-settings-menu (its FR-001, FR-002, FR-010 and the store-on-change behaviour); the settings, ranges, defaults, file and isolation from the city save stay as they are. (1) Main menu: Settings opens a separate screen that replaces the menu buttons; Save stores and returns, Cancel or Esc discards and returns; Reset to defaults only changes the values being edited. (2) In game: Esc opens a pause menu that pauses the city, with Continue, Settings, Exit to main menu and Exit to desktop; Esc or Continue closes it and restores the earlier pause state; with something selected, Esc clears the selection first. (3) Both exits save the city first; if saving fails the game stays in the pause menu and shows the error; from the main menu the player can Continue, start a new city or quit, any number of times in one run. (4) In-game Settings is the same screen as in the main menu, previewing changes live; Save keeps them, Cancel restores the previous look; both return to the pause menu. (5) The pause menu and in-game settings are transparent with no dimming; city panels are hidden and city and camera input is blocked. (6) The floating window, the City panel's Graphics button and F2 are removed; closing the window while editing settings counts as Cancel."

## Relation to feature 001

This feature changes how the graphics settings are reached and confirmed. It **supersedes** these parts of `specs/001-graphics-settings-menu/spec.md`:

- FR-001 and FR-002 (the entry points and the floating menu).
- FR-010 (reset persisting at once).
- The behaviour that every change is stored the moment it is made.
- FR-004 and FR-013 only in that a change now becomes permanent on Save.

Everything else in feature 001 still holds: the exposed settings and their ranges (FR-003, FR-011), the defaults, the per-machine settings file and its handling of missing, corrupt and unknown content (FR-005, FR-007 to FR-009), and the isolation from the city save and the simulation (FR-006, FR-012).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Settings screen with Save and Cancel at the main menu (Priority: P1)

A player at the main menu chooses Settings. The menu buttons give way to a settings screen. They try some values, then either keep them with Save or drop them with Cancel, and are back at the main menu.

**Why this priority**: This is the shared settings screen every other story builds on, and it delivers value without any change to the running city.

**Independent Test**: Launch the game, open Settings, change a value and Cancel, reopen and check the old value; change it and Save, restart the game and check the new value.

**Acceptance Scenarios**:

1. **Given** the main menu, **When** the player chooses Settings, **Then** a settings screen replaces the menu buttons and no floating window is shown.
2. **Given** changed values on the settings screen, **When** the player chooses Save, **Then** the values are stored and the main menu returns.
3. **Given** changed values on the settings screen, **When** the player chooses Cancel or presses Esc, **Then** the values stored before the screen opened stay in effect and the main menu returns.
4. **Given** the settings screen, **When** the player chooses Reset to defaults and then Cancel, **Then** the previously stored values are unchanged.
5. **Given** the settings screen, **When** the player chooses Reset to defaults and then Save, **Then** the defaults are stored.

---

### User Story 2 - Pause menu with live graphics settings (Priority: P1)

A player watching the city presses Esc. The city pauses and a pause menu appears over it, with nothing dimming the view. In Settings they adjust the look and see it on the paused city behind the screen, then Save or Cancel and continue.

**Why this priority**: It is the main request: tuning graphics against the real city, from a menu that behaves like a game menu.

**Independent Test**: Start a city, press Esc, open Settings, change reflection reach and watch the city, Cancel and see the old look return, then Continue.

**Acceptance Scenarios**:

1. **Given** a running city with nothing selected, **When** the player presses Esc, **Then** the city pauses, its panels are hidden and the pause menu shows Continue, Settings, Exit to main menu and Exit to desktop.
2. **Given** anything selected (FR-009), **When** the player presses Esc, **Then** the selection is cleared and the pause menu does not open.
3. **Given** the pause menu over a city that was running, **When** the player chooses Continue or presses Esc, **Then** the menu closes, the panels return and the city runs again.
4. **Given** a city paused before the menu opened, **When** the menu is closed, **Then** the city stays paused.
5. **Given** in-game Settings, **When** the player changes a value, **Then** the city behind the screen shows it within one second.
6. **Given** previewed changes, **When** the player chooses Cancel or presses Esc, **Then** the earlier look is restored and the pause menu returns.
7. **Given** previewed changes, **When** the player chooses Save, **Then** the look stays, is stored and the pause menu returns.
8. **Given** the pause menu or in-game Settings, **When** the player uses the keys or mouse that move the camera, select things, step, change speed or unpause, **Then** nothing happens to the city or the camera.

---

### User Story 3 - Exit to desktop from the pause menu (Priority: P2)

A player leaves the game from the pause menu, knowing the city is saved first.

**Why this priority**: Esc no longer quits the game, so the pause menu needs a way out.

**Independent Test**: Choose Exit to desktop, launch again, Continue, and check the city is where it was left.

**Acceptance Scenarios**:

1. **Given** the pause menu, **When** the player chooses Exit to desktop, **Then** the city is saved and the game closes.
2. **Given** saving fails, **When** the player chooses an exit, **Then** the game stays in the pause menu, shows the error and the city is still there.

---

### User Story 4 - Return to the main menu (Priority: P2)

A player leaves the city for the main menu, then continues it, starts a new one, changes settings or quits, without restarting the game.

**Why this priority**: It completes the pause menu, and the game can be left without it in the first version of the pause menu.

**Independent Test**: In one run go city, main menu, Continue several times, then main menu, New Game, main menu, Continue, and check the right city each time.

**Acceptance Scenarios**:

1. **Given** the pause menu, **When** the player chooses Exit to main menu, **Then** the city is saved and the main menu appears.
2. **Given** the main menu after leaving a city, **When** the player chooses Continue, **Then** the same city resumes.
3. **Given** a new city started from the menu, **When** the player leaves to the main menu and chooses Continue, **Then** that new city resumes and no further city is generated.
4. **Given** the main menu after leaving a city, **When** the player chooses New Game, **Then** the game asks for confirmation before the existing city can be overwritten.
5. **Given** a game launched with options that skip the main menu, **When** the player chooses Exit to main menu, **Then** the main menu appears.

---

### Edge Cases

- Esc pressed while a settings control is being dragged or edited still acts as Cancel, and discards the edit.
- Closing the game window while editing settings discards the unsaved values, then the game saves the city and closes as it does today.
- Closing the game window from the pause menu behaves as closing it during play.
- Opening the pause menu while the camera follows a robot keeps the view; a held movement key has no effect until the menu is closed.
- The window is resized while a menu is open: the menu stays on screen and usable.
- A settings file that cannot be written on Save: the chosen values stay in effect for the session and the trouble is recorded in the game's log.
- A failed city save followed by Continue: the city plays on, and a later exit tries to save again.
- Returning to the main menu while an update is downloading or waiting to be applied keeps that state; the update is still applied only when the game closes. Closing the game during a download abandons it and does not wait for the network.
- Saving a city from the pause menu stores no graphics values in it.

## Requirements *(mandatory)*

### Functional Requirements

**Settings screen**

- **FR-001**: The main menu MUST offer Settings, which replaces the menu buttons with a settings screen.
- **FR-002**: The settings screen MUST be the same from the main menu and from the pause menu, with the same settings, ranges and explanations as feature 001.
- **FR-003**: The screen MUST offer Save, Cancel and Reset to defaults.
- **FR-004**: Changes MUST be stored only on Save; Save returns to the menu the screen was opened from.
- **FR-005**: Cancel and Esc MUST discard all changes made since the screen opened and return to that menu.
- **FR-006**: Reset to defaults MUST change only the values being edited; Cancel after a reset MUST bring back the earlier values.
- **FR-007**: Closing the game window while editing MUST count as Cancel.

**Pause menu**

- **FR-008**: During play, Esc with nothing selected MUST pause the city and open a pause menu with Continue, Settings, Exit to main menu and Exit to desktop.
- **FR-009**: With anything selected - a robot, room, building, organization, gang, building site, metro line or station - Esc MUST clear the selection instead of opening the menu. A room or robot selected inside an open building is cleared first and the building by the next Esc, as today.
- **FR-010**: Continue, or Esc on the pause menu, MUST close it and restore the pause state from before it opened.
- **FR-011**: While the pause menu or in-game Settings is open, city panels MUST be hidden and input that changes the city, the camera or the selection MUST have no effect.
- **FR-012**: The pause menu and in-game Settings MUST NOT dim the city or cover it with a full-screen background, so graphics changes remain visible. The settings controls MAY have a translucent backing directly behind them for readability; the pause menu buttons have none.
- **FR-013**: In-game Settings MUST show each change in the city immediately; Cancel MUST restore the look from before the screen opened.

**Leaving the city**

- **FR-014**: Both exits MUST save the city before leaving it.
- **FR-015**: If saving fails, the game MUST stay in the pause menu, show the error and keep the city loaded.
- **FR-016**: After Exit to main menu, the player MUST be able to continue, start a new city, open Settings or quit, any number of times in one run.
- **FR-017**: The main menu shown after leaving a city MUST reflect the save as it is then, including Continue availability and the New Game confirmation.
- **FR-018**: Continue MUST load the saved city, even when the previous session was started as a new game.

**Removed**

- **FR-019**: The floating graphics window, the City panel's graphics button and the F2 shortcut MUST be removed, and in-game help text MUST describe the new use of Esc.

### Key Entities *(include if feature involves data)*

- **Stored graphics settings**: the player's saved preferences, as defined by feature 001; changes only on Save.
- **Edited settings**: the values shown on the settings screen; previewed in a running city, then either saved or discarded.
- **Pause menu state**: whether play, the pause menu or the settings screen is showing, and whether the city was paused before.
- **City save**: the player's city; written when leaving through the pause menu and never holding graphics settings.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A player reaches the settings screen in one action from the main menu and two from a running city with nothing selected.
- **SC-002**: A change made in in-game Settings is visible in the city within one second.
- **SC-003**: After Cancel, 100% of settings and the city's look match what they were when the screen opened.
- **SC-004**: After Save, quitting and relaunching, 100% of the saved values are in effect.
- **SC-005**: A player can leave to the main menu and continue ten times in one run with the city intact every time, and the tenth visit's frame rate and loading time are within 10% of the first's.
- **SC-006**: No exit from the pause menu ever loses the city, including when saving fails.

## Assumptions

- Esc no longer closes the game during play; closing the window still does, saving the city as today.
- Closing the pause menu restores whether the city was paused; the chosen speed is unchanged.
- The screenshot key keeps working while a menu is open.
- The check for a newer version runs once per run, not on every return to the main menu.
- Launches with options still skip the main menu at startup.
- Exit to main menu asks for no confirmation, as the city is saved first.
- Only graphics settings exist today; the screen is named "Settings" so other groups can be added later.
- The city save format and its version are unchanged.
