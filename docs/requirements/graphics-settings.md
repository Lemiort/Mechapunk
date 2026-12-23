# Graphics settings

What the player tunes about the look of the running city - reflections, shadows, bloom and tone mapping - in one menu reachable from the main menu and the city panel, stored under the user data directory and never touching the city, its save or the simulation.

REQ coverage: REQ-264..REQ-266.

What and why: the engine grew the settings API this rides on (`external/NEE`: `RenderSettings.hpp` - `ApplyRenderSettings`, `LoadRenderSettings`, `SaveRenderSettings` - and the SSR quality fixes on NEE master), and the SSR defaults settled on by mirror-street testing (1 km reach, 128 steps, 12-pixel steps) deserve player control instead of a boot-time constant. The design lives in `specs/001-graphics-settings-menu/` (spec.md, plan.md, data-model.md, contracts/, quickstart.md); the settings are view-layer only - no graphics setting reaches `WorldState`, `SimSettings` or the save, and the same seed plays out identically whatever the settings are.

## Implemented rules

- REQ-264 | The graphics settings store on every change in render-settings.json under the user data directory; loading clamps every exposed value into its range - reach 10..5000 m, step size 1..32 px, step count 8..128, bloom strength 0..0.5 / threshold 0..4 / radius 0.5..3, exposure -4..+4 EV, shadow resolution snapped to 512/1024/2048/4096 - and a missing or malformed file falls back to the shipped defaults (SSR 1 km reach, 128 steps, 12-pixel steps, shadows 4096/1024, bloom strength 0.4, ACES at 0 EV), the engine logging the malformed case once. | app/UserData.hpp, app/GraphicsSettings.hpp, tests/UserDataTests.cpp, tests/GraphicsSettingsTests.cpp
- REQ-265 | The city's Graphics Settings window - the Graphics... button or F2 - exposes SSR on/off, reach, step size and count, shadow resolution (point resolution derived as resolution / 4), bloom and tone mapping with exposure; every change applies through the renderer and stores, the Display header keeps only the draw statistics, and thickness and the roughness band stay hidden at their defaults. | app/GraphicsSettings.cpp, app/GameRenderer.cpp, app/GameWindow.cpp, app/GamePanels.cpp, tests/GraphicsSettingsTests.cpp
- REQ-266 | The main menu's Graphics button opens the same window with no renderer: changes store only and take effect from the next game session, and quitting the menu keeps them. | app/MainMenu.hpp, app/MainMenu.cpp

## Pending user checks

- User to run quickstart.md sections D-E in the game: the city's Graphics Settings window adjusting live and storing (the Graphics... button or F2), every changed setting in effect from the first frame after restart, the main menu's store-only Graphics button, the reset button, and a missing or corrupt render-settings.json falling back to the defaults with exactly one engine warning.
- User to run quickstart.md section F: the SSR look at the shipped defaults on wet streets, and the step size or step count raised at a high window resolution where coverage drops (the REQ-202 revision).
