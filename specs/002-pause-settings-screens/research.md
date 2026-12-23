# Research: Pause Menu and Full-Screen Settings

Findings from the code as of `master` at `3b8c2d3`.

## R1. Who owns the settings

- **Decision**: `main` loads one `GraphicsSettings` and passes it by reference to the menu and to each `Game`.
- **Rationale**: today both load the file separately, so a value whose write failed would be lost at the next screen; the spec keeps it for the session.
- **Alternative**: each host reloads the file - simpler, fails that edge case.

## R2. Draft and committed

- **Decision**: the class holds `committed` and `draft`. Opening copies committed to draft; Save commits and stores; Cancel discards.
- **Rationale**: Cancel and window close need no undo log; both are testable without a window.

## R3. Typed slider values bypass the ranges (existing defect)

- **Finding**: the sliders in `GraphicsSettings.cpp` lack `ImGuiSliderFlags_AlwaysClamp`, so Ctrl+click typing applies and stores out-of-range values until the next load clamps them. This breaks FR-011 of feature 001.
- **Decision**: add the flag to every slider and clamp in `Save()`; fixed in REQ-267.

## R4. Live preview cost

- **Finding**: `ApplyRenderSettings` sets five values; `ShadowPass::SetSettings` drops shadow maps only when a resolution changes.
- **Decision**: apply the whole draft on any change, and committed on Cancel. No diffing.

## R5. Saving before leaving

- **Finding**: `SaveWorldToFile` writes a temporary file and renames it, so a failed save keeps the earlier one. `SimulationHost::Save` pauses the worker and restores its pause state. `Game::Run` today stops and then saves.
- **Decision**: an exit button only records a request; after the frame, `Game` saves while still running. Success returns the outcome without saving again; failure keeps the pause menu open with the message.

## R6. Esc and input

- **Finding**: `Game::Key` returns early when ImGui wants the keyboard, so Esc would be lost while a control is active. `HandleHeldInput` polls keys and mouse; `OnScroll` checks only `WantsMouse`; `RenderFrame` has its own double-click path.
- **Decision**: while a menu is open `Key` handles Esc first, before that check, and passes only F12 through; held input, scroll, double-click and panels are skipped. Closing the menu with a mouse button down counts that press as the UI's, so no click or orbit leaks. With the menu closed, Esc clears the selection first. Today's check in `app/GameWindow.cpp` covers only robot, room and building, so with just an organization, gang, project, line or station selected Esc would quit; the new check covers every field of `Selection` (`app/CityView.hpp`).

## R7. Translucency

- **Decision**: the pause menu is a centred button column with `ImGuiWindowFlags_NoBackground`. The in-game settings screen is a column at the left edge with a background alpha of 0.6. No dim layer. The main menu draws the same body over the splash.
- **Rationale**: controls need a readable backing over a bright city; the rest of the view stays untouched. `theme::BeginPanel` draws its own opaque frame, so it is not used here.
- **Settled by the user (2026-12-23)**: a translucent backing behind the settings controls only; FR-012 says so.

## R8. A second session in one process

- **Findings**: `ImGuiOverlay` allows one instance, so the menu's overlay must be gone before the loading screen. `MainMenu` starts the update check in its constructor and holds the download state. `~Game` leaves its GLFW callbacks installed (harmless: the user pointer is null). Static caches seen (`Prop`, inspector link ids, panel stack) hold no GPU objects.
- **Decision**: one `MainMenu` object for the whole run; its overlay, splash and title font are made and dropped inside `Run()`, which also re-reads the save standing. `~Game` clears its callbacks. The menu object is destroyed before the window and before the updater spawns.
- **Update download**: the menu's destructor joins its workers, and only a connect timeout was found in `app/Updater.cpp`, so the download must take a stop request or a stalled one could hang the exit.
- **Risk left**: GL state or leaks on the second renderer cannot be proven by unit tests; quickstart step 4 checks it in the game.
- **Alternative**: restart the process to reach the menu - avoids the risk but reloads everything and complicates the updater. Keep as the fallback.

## R9. Options after the first session

- **Decision**: a pure function builds the next session's options from the launch options and the menu's choice: `startNew` from the choice; `lookAt`, `cameraPose` and `follow` cleared; save path, seed and city settings kept.
- **Rationale**: `main` only ever sets `startNew` to true today, so Continue after New Game would generate another city.
