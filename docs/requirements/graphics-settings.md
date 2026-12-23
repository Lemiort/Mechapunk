# Graphics settings

What the player tunes about the look of the running city - reflections, shadows, bloom and tone mapping - in one menu reachable from the main menu and the city panel, stored under the user data directory and never touching the city, its save or the simulation.

REQ coverage: REQ-264..REQ-269 (REQ-268 and REQ-269 open).

What and why: the engine grew the settings API this rides on (`external/NEE`: `RenderSettings.hpp` - `ApplyRenderSettings`, `LoadRenderSettings`, `SaveRenderSettings` - and the SSR quality fixes on NEE master), and the SSR defaults settled on by mirror-street testing (1 km reach, 128 steps, 12-pixel steps) deserve player control instead of a boot-time constant. The design lives in `specs/001-graphics-settings-menu/` (spec.md, plan.md, data-model.md, contracts/, quickstart.md); the settings are view-layer only - no graphics setting reaches `WorldState`, `SimSettings` or the save, and the same seed plays out identically whatever the settings are.

## Implemented rules

- REQ-264 | The graphics settings are stored on Save (REQ-267) in render-settings.json under the user data directory; loading clamps every exposed value into its range - reach 10..5000 m, step size 1..32 px, step count 8..128, bloom strength 0..0.5 / threshold 0..4 / radius 0.5..3, exposure -4..+4 EV, shadow resolution snapped to 512/1024/2048/4096 - and a missing or malformed file falls back to the shipped defaults (SSR 1 km reach, 128 steps, 12-pixel steps, shadows 4096/1024, bloom strength 0.4, ACES at 0 EV), the engine logging the malformed case once. | app/UserData.hpp, app/GraphicsSettings.hpp, tests/UserDataTests.cpp, tests/GraphicsSettingsTests.cpp
- REQ-265 | The city's Graphics Settings window - the Graphics... button or F2 - exposes SSR on/off, reach, step size and count, shadow resolution (point resolution derived as resolution / 4), bloom and tone mapping with exposure; every change previews through the renderer and Save stores it (REQ-267), the Display header keeps only the draw statistics, and thickness and the roughness band stay hidden at their defaults. | app/GraphicsSettings.cpp, app/GameRenderer.cpp, app/GameWindow.cpp, app/GamePanels.cpp, tests/GraphicsSettingsTests.cpp
- REQ-266 | The main menu edits the same settings with no renderer, through its Settings button (REQ-267): what is saved there takes effect from the next game session, and quitting the menu keeps it. | app/MainMenu.hpp, app/MainMenu.cpp
- REQ-267 | The settings screen edits a draft: Save clamps it, puts it in effect and stores it - a failed write is logged and the values hold for the run - Cancel drops it, and Reset to defaults changes only the draft. The main menu's Settings button shows the screen in place of the buttons, Esc being Cancel; the in-game window has the same body, where closing it or F2 is Cancel and brings the committed look back. One instance per run, `main`'s, serves the menu and the game, and no slider accepts a typed value out of its range. | app/GraphicsSettings.hpp, app/GraphicsSettings.cpp, app/MainMenu.cpp, app/GameWindow.cpp, app/main.cpp, tests/GraphicsSettingsTests.cpp

## Open and paused steps

The design of these steps lives in `specs/002-pause-settings-screens/` (spec.md, plan.md, research.md, data-model.md, contracts/ui-screens.md, tasks.md). H1 (REQ-267) is done; the rest replaces the in-game window and its entry points (REQ-265). The settings, ranges, defaults and file stay.

#### REQ-268 (Open): H2 - The pause menu, live settings and exit to desktop

- Status: Open (planned, dispatchable)
- Module(s): pause-menu (new); ui; graphics-settings
- Save change: no
- Depends on: H1 (done)
- Do: tasks.md T014-T023. Esc clears any selection first, then pauses the city and opens the pause menu (Continue, Settings, Exit to desktop); closing it restores the pause state from before. Settings previews live over the undimmed city, with a translucent backing behind the controls only. City panels hide and city and camera input is blocked while a menu is open. The exit saves first; a failed save stays in the menu with the error. The floating window, the Graphics... button and F2 go.
- Tests: new `tests/PauseMenuTests.cpp`: every transition of data-model.md "Pause state", and the selection check with each field set alone.
- Check: build, ctest, `python scripts/context_budget.py`.
- Open files: `app/Game.hpp`, `app/GameWindow.cpp`, `app/GamePanels.cpp`, `app/GraphicsSettings.hpp`, `app/GraphicsSettings.cpp`, `app/main.cpp`, `app/CityView.hpp` (`struct Selection`).

#### REQ-269 (Open): H3 - Exit to the main menu

- Status: Open (planned, dispatchable)
- Module(s): pause-menu; menu; updater; ui
- Save change: no
- Depends on: H2
- Do: tasks.md T024-T030. The pause menu gains Exit to main menu; `main` loops menu and game, any number of times in one run. The next session's options come from a pure function, so Continue after a new game loads the save instead of generating another city. The menu is reusable, and an update download stops on request so quitting never waits for the network.
- Tests: `tests/MenuTests.cpp`: the next session's options; `tests/PauseMenuTests.cpp`: the main-menu exit.
- Check: build, ctest, `python scripts/context_budget.py`; the user repeats city to menu and back in the game.
- Open files: `app/main.cpp`, `app/MainMenu.hpp`, `app/MainMenu.cpp`, `app/Updater.hpp`, `app/Updater.cpp`, `app/GameWindow.cpp`, `app/Startup.hpp`, `tests/MenuTests.cpp`.

## Pending user checks

- User to run step 1 of `specs/002-pause-settings-screens/quickstart.md` (REQ-267): the main menu's settings screen with Save, Cancel, Esc and Reset, a typed value out of range, and the in-game window with the same buttons. It replaces sections D-E of 001's quickstart.
- User to start once with a missing and once with a corrupt render-settings.json: the defaults load, with exactly one engine warning for the corrupt one (REQ-264).
- User to run section F of `specs/001-graphics-settings-menu/quickstart.md`: the SSR look at the shipped defaults on wet streets, and the step size or step count raised at a high window resolution where coverage drops (the REQ-202 revision).
