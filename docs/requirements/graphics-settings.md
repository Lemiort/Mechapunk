# Graphics settings

What the player tunes about the look of the running city - reflections, shadows, bloom and tone mapping - in one settings screen reachable from the main menu and the pause menu, stored under the user data directory and never touching the city, its save or the simulation.

REQ coverage: REQ-264..REQ-269 (REQ-269 open).

What and why: the engine grew the settings API this rides on (`external/NEE`: `RenderSettings.hpp` - `ApplyRenderSettings`, `LoadRenderSettings`, `SaveRenderSettings` - and the SSR quality fixes on NEE master), and the SSR defaults settled on by mirror-street testing (1 km reach, 128 steps, 12-pixel steps) deserve player control instead of a boot-time constant. The design lives in `specs/001-graphics-settings-menu/` (spec.md, plan.md, data-model.md, contracts/, quickstart.md); the settings are view-layer only - no graphics setting reaches `WorldState`, `SimSettings` or the save, and the same seed plays out identically whatever the settings are.

## Implemented rules

- REQ-264 | The graphics settings are stored on Save (REQ-267) in render-settings.json under the user data directory; loading clamps every exposed value into its range - reach 10..5000 m, step size 1..32 px, step count 8..128, bloom strength 0..0.5 / threshold 0..4 / radius 0.5..3, exposure -4..+4 EV, shadow resolution snapped to 512/1024/2048/4096 - and a missing or malformed file falls back to the shipped defaults (SSR 1 km reach, 128 steps, 12-pixel steps, shadows 4096/1024, bloom strength 0.4, ACES at 0 EV), the engine logging the malformed case once. | app/UserData.hpp, app/GraphicsSettings.hpp, tests/UserDataTests.cpp, tests/GraphicsSettingsTests.cpp
- REQ-265 | The settings screen exposes SSR on/off, reach, step size and count, shadow resolution (point resolution derived as resolution / 4), bloom and tone mapping with exposure; in a running city, from the pause menu (REQ-268), every change previews through the renderer and Save stores it (REQ-267); the Display header keeps only the draw statistics, and thickness and the roughness band stay hidden at their defaults. | app/GraphicsSettings.cpp, app/GameRenderer.cpp, app/GamePause.cpp, app/GamePanels.cpp, tests/GraphicsSettingsTests.cpp
- REQ-266 | The main menu edits the same settings with no renderer, through its Settings button (REQ-267): what is saved there takes effect from the next game session, and quitting the menu keeps it. | app/MainMenu.hpp, app/MainMenu.cpp
- REQ-267 | The settings screen edits a draft: Save clamps it, puts it in effect and stores it - a failed write is logged and the values hold for the run - Cancel drops it, and Reset to defaults changes only the draft. The main menu's Settings button shows the screen in place of the buttons, Esc being Cancel; the pause menu shows the same screen over the city (REQ-268). One instance per run, `main`'s, serves the menu and the game, and no slider accepts a typed value out of its range. | app/GraphicsSettings.hpp, app/GraphicsSettings.cpp, app/MainMenu.cpp, app/GamePause.cpp, app/main.cpp, tests/GraphicsSettingsTests.cpp
- REQ-268 | In a running city Esc first clears any selection - the room or robot, then the building and every other page - and with nothing selected pauses the city and opens the pause menu: Continue, Settings, Exit to desktop. Continue or Esc closes it and restores the pause from before. Settings shows the settings screen in a column with a translucent backing over the undimmed city, previewing every change; Save keeps the look, Cancel or Esc brings the committed one back, and both return to the pause menu. While a menu is open the panels are hidden and no input but Esc and F12 reaches the city, the camera or the selection. The exit saves the city first and the game closes; a failed save stays in the menu with the error and the city loaded. | app/PauseMenu.hpp, app/PauseMenu.cpp, app/GamePause.cpp, app/GameWindow.cpp, app/GamePanels.cpp, tests/PauseMenuTests.cpp

## Open and paused steps

The design of these steps lives in `specs/002-pause-settings-screens/` (spec.md, plan.md, research.md, data-model.md, contracts/ui-screens.md, tasks.md). H1 and H2 (REQ-267, REQ-268) are done. The settings, ranges, defaults and file stay.

#### REQ-269 (Open): H3 - Exit to the main menu

- Status: Open (planned, dispatchable)
- Module(s): pause-menu; menu; updater; ui
- Save change: no
- Depends on: H2 (done)
- Do: tasks.md T024-T030. The pause menu gains Exit to main menu; `main` loops menu and game, any number of times in one run. The next session's options come from a pure function, so Continue after a new game loads the save instead of generating another city. The menu is reusable, and an update download stops on request so quitting never waits for the network.
- Tests: `tests/MenuTests.cpp`: the next session's options; `tests/PauseMenuTests.cpp`: the main-menu exit.
- Check: build, ctest, `python scripts/context_budget.py`; the user repeats city to menu and back in the game.
- Open files: `app/main.cpp`, `app/MainMenu.hpp`, `app/MainMenu.cpp`, `app/Updater.hpp`, `app/Updater.cpp`, `app/GameWindow.cpp`, `app/Startup.hpp`, `tests/MenuTests.cpp`.

## Pending user checks

- User to run step 1 of `specs/002-pause-settings-screens/quickstart.md` (REQ-267): the main menu's settings screen with Save, Cancel, Esc and Reset, and a typed value out of range. It replaces sections D-E of 001's quickstart.
- User to run steps 2, 3, 5 and 6 of the same quickstart (REQ-268): the pause menu and what it blocks, the live preview with Save and Cancel, an exit whose save fails, and closing the window while editing.
- User to start once with a missing and once with a corrupt render-settings.json: the defaults load, with exactly one engine warning for the corrupt one (REQ-264).
- User to run section F of `specs/001-graphics-settings-menu/quickstart.md`: the SSR look at the shipped defaults on wet streets, and the step size or step count raised at a high window resolution where coverage drops (the REQ-202 revision).
