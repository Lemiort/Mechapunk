# Graphics settings

What the player tunes about the look of the running city - reflections, shadows, bloom and tone mapping - in one menu reachable from the main menu and the city panel, stored under the user data directory and never touching the city, its save or the simulation.

REQ coverage: REQ-264..REQ-266 (open).

What and why: the engine grew the settings API this rides on (`external/NEE`: `RenderSettings.hpp` - `ApplyRenderSettings`, `LoadRenderSettings`, `SaveRenderSettings` - and the SSR quality fixes on NEE master), and the SSR defaults settled on by mirror-street testing (1 km reach, 128 steps, 12-pixel steps) deserve player control instead of a boot-time constant. The design lives in `specs/001-graphics-settings-menu/` (spec.md, plan.md, data-model.md, contracts/, quickstart.md); the settings are view-layer only - no graphics setting reaches `WorldState`, `SimSettings` or the save, and the same seed plays out identically whatever the settings are.

## Open and paused steps

#### REQ-264 (Open): G1 - Graphics settings stored under the user data directory

- Status: Open (planned, dispatchable)
- Module(s): graphics-settings (new); startup (the path helper)
- Save change: no
- Depends on: nothing
- Do: (1) `app/UserData.hpp`: `DefaultRenderSettingsPath()` beside `DefaultSavePath()` - `UserDataDirectory() / "render-settings.json"` - with a `// REQ-264` comment. (2) New `app/GraphicsSettings.hpp`, pure parts header-inline in the `MainMenu.hpp` style, `// REQ-264`: `GameDefaultRenderSettings()` returning the shipped `RenderSettings` - reflections `{enabled true, maxSteps 128, maxDistance 1000.0F, thickness 0.05F, stepScale 12.0F}` (the roughness gate stays at the engine's 0.45/0.75), shadows `{4096, 1024}`, bloom strength 0.4 (threshold/radius/softKnee at the engine defaults), tone mapping `{Aces, 0.0}`; clamp helpers bounding each exposed range (reach 10..5000 m, step size 1..32 px, step count 8..128, bloom strength 0..0.5 / threshold 0..4 / radius 0.5..3, exposure -4..+4 EV); `LoadGraphicsSettings()` (NEE `LoadRenderSettings` over `DefaultRenderSettingsPath()` with `GameDefaultRenderSettings()` as defaults, the loaded value clamped into the ranges, a missing or malformed file falling back to the defaults - the engine logs the malformed case, the game must not double-log) and `StoreGraphicsSettings(settings)` (NEE `SaveRenderSettings` to the same path). (3) Register the module "graphics-settings" in `scripts/context_budget.py` (the entry grows with the files the later steps add) and regenerate `docs/MODULES.md`.
- Tests: `tests/UserDataTests.cpp`: the render settings path ends in "render-settings.json" under the directory. New `tests/GraphicsSettingsTests.cpp` (add to `layout_tests`): `GameDefaultRenderSettings()` equals the shipped collection above; each clamp helper bounds its range at, below and above; save/load round-trip through a temp path preserves the values; a file with unknown keys loads the known values; a missing file yields the defaults fallback.
- Check: build, ctest, `python scripts/context_budget.py`.
- Open files: `app/UserData.hpp`, `app/MainMenu.hpp` (the pure-parts style), `external/NEE/include/RenderSettings.hpp`, `external/NEE/include/ScreenSpaceReflections.hpp`, `external/NEE/include/ShadowPass.hpp`, `external/NEE/include/BloomPass.hpp`, `external/NEE/include/PostProcess.hpp`, `tests/UserDataTests.cpp`, `tests/MenuTests.cpp` (the test pattern), `tests/CMakeLists.txt` (the `layout_tests` list), `scripts/context_budget.py`.

#### REQ-265 (Open): G2 - The Graphics Settings menu in the city

- Status: Open (planned, dispatchable)
- Module(s): graphics-settings (new); rendering (the passthrough); ui (the host wiring)
- Save change: no
- Depends on: G1
- Do: (1) `app/GameRenderer.hpp/.cpp`: `void SetRenderSettings(const RenderSettings&)` calling NEE's `ApplyRenderSettings` on the renderer's three pipelines (all owned privately), `// REQ-265`. (2) New `app/GraphicsSettings.cpp` (add to the `mechapunk` executable's sources in the root `CMakeLists.txt`), the ImGui window per `specs/001-graphics-settings-menu/contracts/graphics-settings-menu.md`: `theme::BeginPanel`/`EndPanel` titled "Graphics Settings", four sections - Screen-space reflections (Enabled checkbox; Reach, Step size and Step count sliders over the G1 ranges, plus the explanatory line that steps are pixels and the march stops at 128, so at very high window resolutions the player raises the step size or count), Shadows (resolution combo 512/1024/2048/4096, point resolution derived as resolution / 4), Bloom (strength, threshold, radius over the G1 ranges), Tone mapping (operator combo None/Reinhard/ACES + exposure slider); every control shows its value; every change applies through the callback and stores via `StoreGraphicsSettings` (store-on-change); unique ImGui ids; thickness and the roughness band stay hidden at their defaults. (3) Host: `app/Game.hpp` gains a `GraphicsSettings` member and an open flag; `app/GameWindow.cpp` constructs it from `LoadGraphicsSettings()`, applies the settings once to the renderer after the GL steps, draws the window when open with an apply callback into `renderer_.SetRenderSettings`, and F2 in `Key()` toggles it. (4) `app/GamePanels.cpp`: a "Graphics..." button beside "Statistics" toggling the window; the tone mapping and bloom controls move out of the "Display" collapsing header (the header keeps the draw statistics); "F2: graphics settings" joins the Controls bullet list, `// REQ-265`.
- Tests: the pure surface is tested in G1; the window is verified by build plus the user in the game (quickstart.md sections D-E).
- Check: build, ctest, `python scripts/context_budget.py`. Never drive or screenshot the game window unless the user says the machine is free.
- Open files: `app/GameRenderer.hpp`, `app/GameRenderer.cpp` (the SSR boot call and the pipeline members), `app/GraphicsSettings.hpp`, `app/UiTheme.hpp` (`theme::BeginPanel`), `app/Game.hpp`, `app/GameWindow.cpp` (`Key()`, the frame loop), `app/GamePanels.cpp` (the "Display" header and the Controls list), the root `CMakeLists.txt` (the `mechapunk` list).

#### REQ-266 (Open): G3 - The Graphics Settings entry in the main menu

- Status: Open (planned, dispatchable)
- Module(s): graphics-settings; menu
- Save change: no
- Depends on: G1, G2
- Do: (1) `app/MainMenu.hpp`: a `GraphicsSettings` member and an open flag (the pure header needs no window). (2) `app/MainMenu.cpp` `DrawFrame()`: a "Graphics" button in the button column beside Continue/New Game/Quit; when open, the window from an instance initialised via `LoadGraphicsSettings()` with no apply callback - the menu has no renderer, changes store only and take effect when the game session starts (the `Game` start loads the same file); quitting from the menu keeps them, `// REQ-266`.
- Tests: none new (ImGui widgets); the store-only behaviour is exercised through G1's save/load tests and the user in the game (quickstart.md section E step 3).
- Check: build, ctest. Never drive or screenshot the game window unless the user says the machine is free.
- Open files: `app/MainMenu.hpp`, `app/MainMenu.cpp` (`DrawFrame()` only).