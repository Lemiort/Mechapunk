# Task AJ: delivery - the game updates itself

Status: re-planned 2026-12-20 around GitHub Releases (itch.io dropped,
decision 1); AJ1-AJ6 not started.

## What and why

Players should be able to install the game and have it update itself. Two
things stand in the way. The game reads and writes its save and its UI
settings in the working directory - `mechapunk-save.json`,
`mechapunk-ui.ini`, `mechapunk-buildings-ui.ini` - and the bundle's
launcher changes to the install folder first, so an update that replaces
the install folder endangers the city. And there is no release ritual:
the `bundle` target makes a zip, but nothing names a version, ships it or
tells a running game about a newer one.

The update source is GitHub Releases on this public repository - a file
host, chosen by the user. The updater lives in the game: it asks
`releases/latest` whether a newer version stands, downloads and verifies
it, stages it under `%LOCALAPPDATA%`, and the launcher applies it the next
time the player starts the game.

## Decisions (2026-12-20)

1. **itch.io is out.** The user read its content rules - they target
   mass-produced AI pages - and chose not to navigate them. The cover
   scripts in `tools/comfy/` stay useful for art anywhere. GitHub
   Releases hosts the zips: free, an API, the repository already public.
   Unauthenticated API calls (60 an hour) are enough for a start-up check.
2. **The save and the settings move** (AJ1): `%LOCALAPPDATA%\Mechapunk`
   by default, `--save` keeps overriding. The install folder then holds
   game files only - which is what makes mirroring it safe (decision 7).
3. **No save-format change.** The save version stays 83 and `kGameVersion`
   stays 0.83.0; the files only live elsewhere.
4. **The one-time pickup moves, it does not copy** (user confirmed): when
   the game would continue, the new location holds no save, `--save` was
   not given and the working directory holds `mechapunk-save.json`, the
   save moves to the new location and the log says so - one source of
   truth beats two diverging copies. A failed move logs an error and
   starts a new city, as an unreadable save does.
5. **Two versions, two jobs.** `kGameVersion` (Save.hpp) is the
   save-compatibility marker and moves only with `kCurrentSaveVersion`.
   `MECHAPUNK_VERSION` (root CMakeLists.txt) is the release version -
   and AJ2 compiles it into the binary, so the game knows what it is.
6. **The check.** Once a start-up, on a worker: `releases/latest`, parsed
   with glaze (the sim already serializes with it), the tag's version
   compared component-wise with the compiled-in one. A failure - no
   network, no release, a parse error - is silent and logged; the game
   never blocks on it.
7. **The update flow.** Download the zip and its `.sha256` to
   `%LOCALAPPDATA%\Mechapunk\update`, verify the hash (bcrypt's SHA256),
   extract with the `tar.exe` Windows ships (a zip is a zip to bsdtar),
   stage it, and write the marker plus an apply script holding the
   concrete paths. **The apply happens on the next start, through
   Mechapunk.bat**: it mirrors the staging folder over the install folder
   (`robocopy /MIR`, excluding the bat itself, which ships with the
   bundle and never changes), clears the marker and starts the game. No
   helper process, no automatic relaunch: the update lands when the
   player next starts. Launching `mechapunk.exe` directly skips the
   apply - the README teaches the bat.
8. **Windows built-ins only**: `URLDownloadToFile` (shell32) for the
   downloads, bcrypt for the hash, `tar.exe` for the extraction - no new
   Conan dependencies, no COM fiddling.
9. **Publishing** (AJ6): `scripts/release.ps1` reconfigures the build
   with the version, builds the bundle, hashes the zip and
   `gh release create`s the tag, the release and the assets (the user's
   `gh` is authenticated). The version number and the notes stay human.
10. **Not in this task.** Delta patching (full zips are fine at this
    size), code signing, Linux and macOS bundles, beta channels, winget
    manifests, an automatic relaunch after the apply, and moving the F12
    screenshots (throwaway; the install folder holds them today).

## Steps

### - [ ] AJ1. The save and the UI settings move to %LOCALAPPDATA% (startup, ui)
**Depends on:** nothing. **Save change:** no (the format is untouched; the file moves).
**Open:** `app/Startup.hpp` (`Options::savePath`), `app/Startup.cpp`
(`rg -n "savePath" app/Startup.cpp` - the default, `--save` and
`LoadOrCreateWorld`), `app/GameWindow.cpp` (the `mechapunk-ui.ini`
overlay; it already includes Startup.hpp), `app/BuildingLab.cpp` (the
`mechapunk-buildings-ui.ini` overlay), `external/NEE/src/ImGuiOverlay.cpp`
(read only: `io.IniFilename` takes any path, absolute included),
`docs/PLAYER_README.md` and `ROADMAP.md`
(`rg -n "mechapunk-save" docs ROADMAP.md`).
**Do:**
1. A helper in `app/Startup.*`: the user data directory
   (`%LOCALAPPDATA%\Mechapunk`, created on first use) and the default
   save path under it. `Options::savePath` defaults to it; `--save` keeps
   overriding.
2. The one-time pickup (decision 4) in `LoadOrCreateWorld`: when the game
   would continue, the resolved save does not exist, `--save` was not
   given and the working directory holds `mechapunk-save.json`, the file
   moves to the resolved path (the directory created first) and the log
   says where from and to. A failed move logs an error and starts a new
   city.
3. Both overlays take the absolute ini path under the user data directory
   (`GameWindow.cpp`, `BuildingLab.cpp`), the helper exported from
   Startup.
4. Docs: `docs/PLAYER_README.md` (shipped as the bundle's README.md) says
   the save and the settings live in `%LOCALAPPDATA%\Mechapunk` and where
   to delete for a new city; `ROADMAP.md`'s building section drops the
   working-directory save for the new location and the `--save` escape.
**Tests:** none new - no test binary links `app/Startup.cpp`
(`mechapunk_layout` does not list it); the check is the game itself.
**Check:** build, ctest. In the game: the first start moves the
working-directory save to `%LOCALAPPDATA%\Mechapunk` and says so; later
saves, F5 and both ini files land there; `--save scratch.json` still
writes where it is told; `tools/drive-game.ps1` still drives.

### - [ ] AJ2. The game knows its release version (build, ui)
**Depends on:** nothing. **Save change:** no.
**Open:** root `CMakeLists.txt` (`rg -n "MECHAPUNK_VERSION" CMakeLists.txt`
- the cache variable, the bundle name), `app/GamePanels.cpp` (the City
window's rows: `rg -n "robots|speed" app/GamePanels.cpp | head`).
**Do:**
1. Root CMakeLists.txt compiles the version into the game:
   `target_compile_definitions(mechapunk PRIVATE MECHAPUNK_RELEASE_VERSION="${MECHAPUNK_VERSION}")`.
2. The City window grows a line with the version, read of the macro; the
   update banner of AJ3-AJ4 stands beside it.
**Tests:** none - a define and a line.
**Check:** build, ctest; the game shows its version.

### - [ ] AJ3. The update check (updater (new), tests)
**Depends on:** AJ2. **Save change:** no.
**Open:** `app/main.cpp` / `app/GameWindow.cpp` (where the first frame
runs: `rg -n "GameWindow|main" app/main.cpp`), `sim/src/Save.cpp` (the
glaze read pattern: `rg -n "glaze|json" sim/src/Save.cpp | head`),
`tests/CMakeLists.txt`, the module tables only by
`rg -n "loading-screen" docs/MODULES.md scripts/context_budget.py`.
**Do:**
1. New `app/Updater.hpp`: the pure parts, header-inline so any test can
   read them - `CompareVersions` (the `v`-tagged versions as number
   lists) and `ParseLatestRelease` (the `releases/latest` JSON:
   `tag_name` and the zip asset's `browser_download_url`, read with
   glaze).
2. New `app/Updater.cpp`: the check - `URLDownloadToFile` into
   `%LOCALAPPDATA%\Mechapunk\update\latest.json`, parse, compare; the
   outcome in a small result struct the UI reads each frame. Started on a
   `std::jthread` once the first frame is up; every failure logs through
   spdlog and leaves the result "no update known".
3. The module "updater" (`Updater.hpp`, `Updater.cpp`) in
   `scripts/context_budget.py` and `docs/MODULES.md`.
4. `tests/UpdateVersionTests.cpp` in `layout_tests` (beside
   `RouteWalksTests.cpp` in `tests/CMakeLists.txt`): the comparison and
   the parse on hand-written JSON - newer, older, equal, a missing asset,
   malformed JSON.
**Check:** build, ctest (ContextBudget passes); in the game: against a
real newer release the City window shows the banner, with the network
down it stays silent and the log says why.

### - [ ] AJ4. Download, verify and stage (updater, ui)
**Depends on:** AJ3. **Save change:** no.
**Open:** `app/Updater.cpp` (the flow of decision 7), `app/GamePanels.cpp`
(the banner becomes a button), root `CMakeLists.txt` (the `mechapunk`
target grows `bcrypt`), `docs/PLAYER_README.md`.
**Do:**
1. The download: the zip and its `.sha256` asset into the update folder,
   `URLDownloadToFile` on the same worker; the hash checked with bcrypt
   (`BCryptHashData` over the file), a mismatch deletes both files and
   logs.
2. The stage: `tar.exe -xf` into `%LOCALAPPDATA%\Mechapunk\update\staging`,
   then the marker and the apply script with the concrete paths (the
   staging subfolder, the install folder read of the exe's own path).
3. The UI: the banner's button starts the download, the line shows the
   state (downloading, staged - applies on the next start, failed);
   `docs/PLAYER_README.md` grows an Updating section.
**Tests:** the hash check and the staging on hand-made files (a zip and a
wrong hash) - the rest needs a real release and is checked in the game.
**Check:** build, ctest; the end-to-end run waits for the first release
(AJ6) - until then a staged folder is mirrored by hand (AJ5).

### - [ ] AJ5. The launcher applies the staged update (build, ui)
**Depends on:** AJ4. **Save change:** no.
**Open:** root `CMakeLists.txt` (the bundle's bat generation:
`rg -n "Mechapunk.bat" CMakeLists.txt`), `docs/PLAYER_README.md`.
**Do:**
1. The generated `Mechapunk.bat` grows the apply: when the marker exists,
   call the apply script - `robocopy` the staging subfolder over the
   install folder with `/MIR /XF Mechapunk.bat /NFL /NDL /NJH /NJS`,
   clear the marker, then start the game as today. The apply script is
   written by AJ4's stage step; the bat only calls it.
2. `docs/PLAYER_README.md`: updating is automatic - the game says when an
   update is staged, and the next start through Mechapunk.bat applies it;
   starting `mechapunk.exe` directly skips the apply.
**Check:** build the bundle; stage a hand-made update (a renamed file is
enough), double-click the bat - the mirror lands, the marker clears, the
game starts; a second start without a marker behaves as today.

### - [ ] AJ6. The publish script (scripts, docs)
**Depends on:** AJ2 (the version lands in the binary). **Save change:** no.
**Open:** root `CMakeLists.txt` (the bundle target), `scripts/` (the
script's home; `tools/drive-game.ps1` is the house PowerShell style),
`ROADMAP.md` (the ritual lands beside the building section).
**Do:**
1. `scripts/release.ps1`: takes the version and the notes; reconfigures
   the build tree with `-DMECHAPUNK_VERSION=<version>`, builds the
   `bundle` target, hashes the zip (`Get-FileHash` -SHA256 into a
   `.sha256` file beside it), and runs
   `gh release create v<version> <zip> <sha256> --title "Mechapunk
   <version>" --notes <notes>` - which tags and publishes in one step.
   It asks for confirmation before the `gh` call, and refuses a version
   whose release already exists.
2. `ROADMAP.md` grows the ritual beside the building section: pick the
   version, run the script, write the notes.
**Tests:** none - a script.
**Check:** `pwsh scripts/release.ps1 0.1.1 "notes"` stops at the
confirmation when the release exists or the version is odd; with `-Confirm`
on a fresh version it publishes - the first real release is the user's
call, and AJ3/AJ4's end-to-end check rides on it.

## Release ritual (once AJ1-AJ6 are done)

1. Pick the version (`MECHAPUNK_VERSION`'s next number; no file moves -
   the script passes it - unless the save format changed, which would
   bump `kCurrentSaveVersion` and `kGameVersion` instead).
2. `pwsh scripts/release.ps1 <version> "<notes>"`.
3. Players see the banner in game; the update applies on their next start
   through Mechapunk.bat.
