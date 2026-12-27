# Shell and updater

The game's shell: startup, loading screen, main menu, async boot asset loading, the updater and releases, save and UI settings paths, and the publish ritual.

REQ coverage: REQ-196..REQ-201, REQ-219..REQ-225, REQ-232..REQ-241.

## Implemented rules

- REQ-196 | [visual] Launching the game shows a black full-viewport window with a centred status line while the world loads: reading the save, rebuilding the city, generating a new one. | app/LoadingScreen.cpp
- REQ-197 | The last frame "Preparing the game ..." stays until the first game frame; the loading overlay is destroyed before the Game's own ImGui overlay (one context per thread). | app/Startup.cpp, app/main.cpp
- REQ-198 | RunGame starts the game on the loading screen: LoadWorldOnScreen wraps LoadOrCreateWorld, which reports each slow step through a status sink. | app/Startup.cpp, app/Startup.hpp
- REQ-199 | [visual] The loading screen shows a spinner under the status: a faint ring with a bright arc, drawn with the ImGui draw list (no raw GL), turning steadily from ImGui's clock. | app/LoadingScreen.cpp
- REQ-200 | The world load (read save, rebuild, generate) runs on a std::jthread while the main thread keeps the screen alive and responsive. | app/Startup.cpp
- REQ-201 | The worker reports steps through a mutex-guarded slot; the main thread shows the latest status, joins, rethrows failures; the slot is declared before the thread, joined before destruction. | app/Startup.cpp
- REQ-219 | Boot assets load through NEE's AsyncAssetLoader: ~49 textures decode and models import on the loader's workers (at most 4) beside the world worker, overlapping instead of following each other. | app/BootAssets.cpp
- REQ-220 | Required assets - the 7 surface textures, flat normal and 3 primitive models - end the boot on failure, rethrown so main logs it and exits. | app/Startup.cpp
- REQ-221 | Optional assets (patterns, posters, interiors atlas, kit/part/infra/train meshes) warn per file and degrade; a missing pattern map leaves just that pattern plain. | app/BootAssets.cpp
- REQ-222 | The renderer consumes prepared data (Texture2D(DecodedImage), Mesh(material, ModelData)); without a prepared pointer every load stays exactly as today (the lab). | app/GameRenderer.cpp
- REQ-223 | The city's meshes - ornaments with accent/soft variants, robot parts, metro infrastructure, train pieces - consume prepared ModelData, falling back to synchronous import per piece. | app/ModelSet.hpp
- REQ-224 | The renderer's GL work runs as labelled GlSteps (shaders/pipelines, texture uploads/materials, primitive meshes), one per frame under the loading screen; the Game takes the finished renderer. | app/GameRenderer.cpp
- REQ-225 | [visual] The loading screen shows the world worker's step, then the loader's done-over-total progress, then each GL step's label, then "Preparing the game ..." until the first frame. | app/Startup.cpp
- REQ-232 | The save and the UI settings move to %LOCALAPPDATA%\Mechapunk; --save keeps overriding; a one-time pickup moves the working-directory mechapunk-save.json there when continuing. | app/UserData.hpp, app/Startup.cpp
- REQ-233 | The game knows its release version: MECHAPUNK_VERSION compiled in, shown in the menu corner and the City window. | app/GamePanels.cpp, app/MainMenu.cpp
- REQ-234 | A main menu comes before any world: splash cropped to fill, Continue, New Game (confirms; overwrites at the next save), Quit; any argument skips it, keeping scripts and shots working. | app/MainMenu.hpp, app/MainMenu.cpp, app/main.cpp, tests/MenuTests.cpp
- REQ-235 | An update check runs from the menu on a worker, once per start: releases/latest parsed with glaze (unknown keys allowed), compared component-wise with the compiled-in version; failures are silent and logged. | app/Updater.hpp, app/Updater.cpp, tests/UpdateVersionTests.cpp
- REQ-236 | The update downloads in-process (libcurl, Schannel on Windows), verifies with the tree's own SHA256 and stages under a per-install update folder (miniz extraction, marker). | app/Updater.cpp, app/UpdateFiles.hpp, tests/UpdateFilesTests.cpp
- REQ-237 | A tiny updater exe mirrors the staging over the install folder at clean exit - it waits for the spawning pid, retries five times, clears the marker; a crash spawns nothing. | tools/updater/main.cpp, tools/updater/UpdateApply.hpp, tests/UpdateApplyTests.cpp
- REQ-238 | The updater links statically (decision 19) and replaces itself after the mirror (ReplaceOwnUpdater); any failure renames the old back. | tools/updater/UpdateApply.hpp, tests/UpdateApplyTests.cpp
- REQ-239 | Every install checks and stages by itself (update/<key> from the install path's SHA256); zips, staging and the shared layout's leftovers are cleaned up so the data directory stops growing. | app/UpdateFiles.hpp, tests/UpdateFilesTests.cpp
- REQ-240 | The menu warns before Continue on a save whose version stands outside the window (ReadSaveStanding + sim::ParseSaveVersion): start the new city or stay. | app/MainMenu.cpp, app/Startup.cpp, sim/src/Save.cpp, tests/MenuTests.cpp, tests/SaveTests.cpp
- REQ-241 | The publish ritual: scripts/release.ps1 reconfigures with the version, builds the bundle, hashes the zip and gh release create's the tag (with -Confirm for unattended runs). | scripts/release.ps1

## Pending user checks

- User to check the loading screen in the game: the status of each step while the world loads, the spinner turning under it, then "Preparing the game ..." until the first frame.
- User to check the boot in the game: the screen turns through the asset loads and the renderer's GL steps with their labels, then the city appears.
- The first real release awaits the user's call (the end-to-end update check rides on it).
