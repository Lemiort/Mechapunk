# Task AJ: delivery - install and update through itch.io

Status: planned 2026-12-20, not started.

## What and why

Players should be able to install the game and have it update itself. Two
things stand in the way. The game reads and writes its save and its UI
settings in the working directory - `mechapunk-save.json`,
`mechapunk-ui.ini`, `mechapunk-buildings-ui.ini` - and the bundle's
launcher changes to the install folder first, so the folder players
extract is their save folder, and anything that replaces the install
endangers the city. And there is no release ritual: the `bundle` target
makes a zip, but nothing names a version, ships it or updates anyone.

The channel is itch.io. `butler push` from the dev machine, and the itch
app keeps every player up to date by itself - diff uploads, so the
asset-heavy releases stay cheap, and `--userversion` names the build.
GitHub is not a storefront here (the repo is build infrastructure), and a
built-in updater would only duplicate what the itch app already does, so
neither is in scope. The work is therefore: make the install folder safe
to replace (AJ1), make the release a repeatable ritual (AJ2), and set the
page up once (AJ3).

## Decisions (2026-12-20)

1. **The save and the settings move.** `mechapunk-save.json` and the two
   ini files default to `%LOCALAPPDATA%\Mechapunk`, created on first use;
   the install folder is then read-only in practice. `--save FILE` keeps
   overriding (dev scratch saves, `tools/drive-game.ps1`), relative names
   staying relative to the working directory. The sim runner's `--save`
   and `--load` are explicit and dev-facing, and stay as they are.
2. **No save-format change.** The save file just lives elsewhere: the
   save version stays 83 and `kGameVersion` stays 0.83.0 (rule 3 is about
   the format, and the format does not move).
3. **The one-time pickup moves, it does not copy.** When the game would
   continue (no `--new`/`--seed`/`--town`), the new location holds no
   save, `--save` was not given and the working directory holds
   `mechapunk-save.json`, the save moves to the new location and the log
   says so - one source of truth beats two diverging copies. The game has
   no players yet; the pickup is for the dev machine's own city. A failed
   move logs an error and starts a new city, as an unreadable save does.
4. **Two versions, two jobs.** `kGameVersion` (Save.hpp) is the
   save-compatibility marker and moves only with `kCurrentSaveVersion`;
   it is not a release counter. `MECHAPUNK_VERSION` (root CMakeLists.txt,
   the bundle name) is the release version: bumped per release, tagged
   `v<version>`, and passed to butler as `--userversion`.
5. **The ritual runs on the dev machine, not CI.** LLVM-MinGW is proven
   there and the bundle target already packs the zip; the push is one
   script call (`scripts/release.ps1`). Automating it in CI needs a
   Windows builder decision - a self-hosted runner on a public repo has
   its own risks - and is deferred until releases are routine. The CI
   build job stays a simulation job.
6. **itch channels: `windows` stable, `beta` early.** The project moves
   fast enough that a beta channel is worth the two words. The page setup
   is manual (AJ3): an agent cannot create the itch project.
7. **Not in this task.** A built-in updater (the itch app is the
   updater), winget manifests (they point at GitHub assets), Linux and
   macOS bundles, code signing, delta patching (butler does diffs), and
   moving the F12 screenshots out of the working directory (throwaway,
   and the install folder holds them today).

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
2. The one-time pickup (decision 3) in `LoadOrCreateWorld`: when the game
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

### - [ ] AJ2. The release script (scripts, docs)
**Depends on:** AJ1 - a public release ships safe saves. **Save change:** no.
**Open:** root `CMakeLists.txt` (the bundle target and `MECHAPUNK_VERSION`
at its head), `scripts/` (the script's home; `tools/drive-game.ps1` is the
house PowerShell style), `ROADMAP.md` (the ritual lands beside the
building section).
**Do:**
1. `scripts/release.ps1`: takes the version and the channel (`windows` or
   `beta`); reconfigures the build tree with `-DMECHAPUNK_VERSION=<version>`,
   builds the `bundle` target, then `butler push
   dist/Mechapunk-<version> <target>:<channel> --userversion <version>`.
   The butler target is a constant at the head, to fill in when the page
   exists (AJ3). Without butler on PATH it explains where to get it and
   stops; it never tags and never pushes to git - the tag stays a human
   step after the build is seen to run.
2. `ROADMAP.md` grows the ritual beside the building section: bump the
   version, run the script, tag `v<version>`, push.
**Tests:** none - a script.
**Check:** `pwsh scripts/release.ps1 0.1.0 beta` reconfigures, builds the
bundle under the right name and stops at butler with the install hint
while butler is missing; with butler installed and logged in it pushes.

### - [ ] AJ3. The itch page and the first push (manual, the user)
**Depends on:** AJ2. **Save change:** no.
Not code, a checklist: create the project (grab the name `mechapunk`
early), Windows platform, icon and banner, screenshots (the game's F12
already produces them), channels `windows` and `beta`; fill the butler
target into `scripts/release.ps1`. Then the first push
(`release.ps1 0.1.0 beta`) and, as the proof, the itch app updating a
second install.
**Check:** the page shows the build; the app offers the update.

## Release ritual (once AJ1-AJ3 are done)

1. Pick the version (`MECHAPUNK_VERSION`'s next number; no file moves -
   the script passes it - unless the save format changed, which would
   bump `kCurrentSaveVersion` and `kGameVersion` instead).
2. `pwsh scripts/release.ps1 <version> <windows|beta>`.
3. Watch the build run once; then tag `v<version>` and push the tag.
