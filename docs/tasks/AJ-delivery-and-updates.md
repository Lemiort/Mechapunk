# Task AJ: delivery - the game updates itself, optionally

Status: re-planned twice on 2026-12-20; the second pass adds the main menu
(user's proposal) after GitHub Releases replaced itch.io. AJ1-AJ7 are done;
the first real release is the user's call.

## What and why

Players should be able to install the game, update it themselves, and start
over a city without the install folder standing between them. Three things
stand in the way. The game reads and writes its save and its UI settings in
the working directory - `mechapunk-save.json`, `mechapunk-ui.ini`,
`mechapunk-buildings-ui.ini` - and an update that replaces the install folder
endangers the city. The game boots straight into the city, with nowhere for
an update question to be asked politely. And there is no release ritual: the
`bundle` target makes a zip, but nothing names a version, ships it or tells a
running game about a newer one.

The update source is GitHub Releases on this public repository - a file host,
chosen by the user. The game asks `releases/latest` whether a newer version
stands, downloads and verifies it, stages it under `%LOCALAPPDATA%`, and the
launcher applies it the next time the player starts the game. The question is
asked once per start, from the main menu, and ignored freely: an update is
never forced.

## Decisions (2026-12-20)

1. **itch.io is out.** The user read its content rules - they target
   mass-produced AI pages - and chose not to navigate them. The cover
   scripts in `tools/comfy/` stay useful for art anywhere. GitHub
   Releases hosts the zips: free, an API, the repository already public.
   Unauthenticated API calls (60 an hour) are enough for a start-up check.
2. **A main menu comes first** (user's proposal, second pass): the splash
   art, Continue, New Game and an optional Update button live before any
   world exists. The menu also gives the update check its idle seconds - the
   check fires the moment the menu appears, on a worker, and the Update
   button can materialize while the player reads the menu.
3. **New Game confirms, then overwrites**: with a save present the menu asks
   first - the city is overwritten at the next save, not at the click. No
   save slots; that is a feature of its own if ever wanted.
4. **The splash is the text-less cover art we already have** (user's
   choice): copied into `assets/textures/splash.png` and blur-filled or
   letterboxed to the window. A dedicated 16:9 render is one flag away
   (`tools/comfy/generate-cover.ps1 -Width ... -Height ...`) whenever a
   generation session happens.
5. **The save and the settings move** (AJ1): `%LOCALAPPDATA%\Mechapunk`
   by default, `--save` keeps overriding. The install folder then holds
   game files only - which is what makes mirroring it safe (decision 10).
6. **No save-format change.** The save version stays 83 and `kGameVersion`
   stays 0.83.0; the files only live elsewhere.
7. **The one-time pickup moves, it does not copy** (user confirmed): when
   the game would continue, the new location holds no save, `--save` was
   not given and the working directory holds `mechapunk-save.json`, the
   save moves to the new location and the log says so - one source of
   truth beats two diverging copies. A failed move logs an error and starts
   a new city, as an unreadable save does.
8. **Two versions, two jobs.** `kGameVersion` (Save.hpp) is the
   save-compatibility marker and moves only with `kCurrentSaveVersion`.
   `MECHAPUNK_VERSION` (root CMakeLists.txt) is the release version -
   AJ2 compiles it into the binary, so the game knows what it is, and the
   menu shows it.
9. **The check.** Once a start, from the menu, on a worker: `releases/latest`,
   parsed with glaze (the sim already serializes with it), the tag's version
   compared component-wise with the compiled-in one. A failure - no network,
   no release, a parse error - is silent and logged; the menu never blocks
   on it and never nags twice in one start.
10. **The update flow** (revised 2026-12-20 by decision 14). Download the
    zip and its `.sha256` to `%LOCALAPPDATA%\Mechapunk\update`, verify the
    hash (the tree's own SHA256), extract with miniz, stage it and write the
    marker. **The apply happens at a clean exit, through a tiny updater
    exe**: when the marker stands, the game spawns `mechapunk-update.exe`
    detached at its last clean moment, passing the paths and its own
    process id; the updater waits for the game to exit - so the mirror
    never runs while the install folder holds an open file - mirrors the
    staging payload over the install folder (plain std::filesystem,
    skipping the updater's own exe; decision 16 has the updater replace
    itself after the mirror) and clears the marker. No relaunch: the next
    start is the new version. A crashed game spawns nothing, the marker
    stays and the next clean exit tries again. The old shape - the apply
    script and Mechapunk.bat applying it on the next start - is gone.
11. **Windows built-ins only** (revised 2026-12-20 by decision 14; the
    original choice stands for the shape of the code, the libraries moved):
    `URLDownloadToFile` (shell32) for the downloads, bcrypt for the hash,
    `tar.exe` for the extraction. Decision 14 replaced all three.
12. **Publishing** (AJ7): `scripts/release.ps1` reconfigures the build
    with the version, builds the bundle, hashes the zip and
    `gh release create`s the tag, the release and the assets (the user's
    `gh` is authenticated). The version number and the notes stay human.
13. **Not in this task.** Delta patching (full zips are fine at this
    size), code signing, Linux and macOS bundles, beta channels, winget
    manifests, an automatic relaunch after the apply, save slots, and
    moving the F12 screenshots (throwaway; the install folder holds them
    today).
14. **The libraries move off the Windows built-ins** (user-driven,
    2026-12-20): no `windows.h`, bcrypt or urlmon in the game code, no
    `.bat`/`.cmd` scripts - the apply becomes a tiny compiled updater exe
    ("like other games do"), decision 10 revised above. What landed, after
    the conan probe: **miniz** (conan) extracts the zip; the download
    shells out to the **curl the OS carries** on both platforms (one
    synchronous process line in `Platform.hpp`, the OS cert store
    verifies); the hash is a **small in-tree SHA256** in `UpdateFiles.hpp`,
    tested against the RFC vectors. Rejected on the probe's facts:
    cpp-httplib's TLS is OpenSSL-only and openssl publishes no mingw
    binaries - its conan build dies on a cygwin perl the build environment
    injects; picohash is absent from conan-center. The updater exe is the
    only place a process wait lives, and startup's working-directory
    guard (a double-click must find the assets without `cd /d %~dp0`) the
    only place an exe path is read - both in `Platform.hpp` or the
    updater's own tiny main.
15. **The download moves in-process** (user-driven, 2026-12-20, after the
    curl.exe probe): the user did not want to rely on an external tool, so
    the download becomes **libcurl** (conan, 8.24.0) linked in-process -
    `curl_easy_perform` with a write-to-file sink in `Updater.cpp`, no
    process spawned. On Windows the recipe carries **Schannel**, the OS'
    own TLS and cert store, compiled into the library; elsewhere openssl,
    which builds fine on Linux (only the mingw path failed). The conanfile
    becomes a `conanfile.py` so the option can branch on `settings.os`; a
    txt file cannot. `RunProcessSync` leaves `Platform.hpp` with curl - the
    spawn and wait lines stay for the updater exe. The same day the game's
    two silent self-exits got their diagnostic: the window's close callback
    and the Esc that closes both log now, so the next occurrence says in
    the log who asked.
 16. **The updater updates itself** (user-driven, 2026-12-20, from the
    question "how does the updater update itself?"): decision 10's mirror
    skips the updater's exe - a running exe cannot be overwritten, Windows
    answers a sharing violation on writes to the image file, POSIX
    ETXTBSY - and "never self-updates" froze every install on the first
    updater it ever got. The user picked the modular shape, the updater
    owning its own replacement: after the mirror, `ReplaceOwnUpdater`
    (`UpdateApply.hpp`, read by `UpdateApplyTests.cpp`) renames the
    running exe aside - a running exe can be renamed and deleted, Windows
    holds the image with share-delete, POSIX detaches the inode - copies
    the payload's over its path, removes the old and lets the process
    exit from the renamed image. Any failure renames the old back: the
    install folder never loses its updater, the marker stands and the
    next clean exit tries again. A payload without an updater leaves the
    installed one alone.
 17. **The menu warns before Continue on another version's save**
    (user-driven, 2026-12-20, from the question "do you have a warning
    dialog if the save loaded on Continue has a different version?"): an
    update that raises the save version leaves the player's city at a
    version this game no longer reads - and Continue, live on the save's
    existence alone, used to drop the player into a new city with nothing
    on screen saying so (the old save survived as `.broken`, the boot's
    doing, but only the log knew). The user picked the menu-side
    pre-check: `ReadSaveStanding` (`Startup.cpp`, replacing
    `SaveAvailable`) reads the version from the save's head -
    `sim::ParseSaveVersion` (`Save.hpp/.cpp`, read by `SaveTests.cpp`),
    a bounded prefix, no parse of the city - and the menu
    (`MainMenu.hpp/.cpp`, read by `MenuTests.cpp`) warns before Continue
    when the version stands outside the window: the save's version, the
    window this game reads, and the choice - start the new city (the
    boot keeps the old save as `.broken`) or stay. A version that
    cannot be read is left to the boot's refusal.
  18. **The apply retries before it gives up** (user-driven, 2026-12-20,
     from the first real update's failure): the 0.1.0 install staged
     v0.1.1 and quit through the menu - the clean-exit path that spawns
     the updater - yet the apply left the install folder untouched and
     the marker standing, and nothing recorded why: the game's log died
     with its console and the updater exe is silent by design. Re-running
     the same binary and args lands the apply, and the diagnosis
     reproduced the failure class once: a transient lock right after the
     extraction's bulk write - a scan holding a freshly extracted file,
     the copy answering a sharing violation. Decision 10's contract made
     that cost the player a whole launch-and-quit cycle, so the updater
     retries the apply - mirror and self-replacement together,
     `ApplyWithRetry` (`UpdateApply.hpp`, read by `UpdateApplyTests.cpp`),
     five attempts with two seconds between them. Repeating is safe: the
     mirror copies over and purges, and a failed replacement renames the
     old exe back, so every attempt starts from a whole install; the
     marker clears only when an attempt lands whole and still stands when
     the attempts run out. The game's log, which until then died with its
     console, rotates under the user's data directory now (`main.cpp`'s
     `SetupLogging`), so the spawn leaves a trace too.
19. **The updater links statically** (user-driven, 2026-12-21,
    from the 0.1.2 install's failed 0.1.3 apply): decision 18's retry
    window could not fix the real failure, which was deterministic,
    not transient. The updater exe linked dynamically, so at startup
    Windows mapped `libc++.dll` and `libunwind.dll` **from its own
    folder - the install folder it mirrors onto** - and a mapped image
    cannot be overwritten: the mirror lost on those two DLLs on every
    attempt, eight seconds of retrying notwithstanding. (The scratch
    re-runs that "proved" a transient lock succeeded only because they
    ran the updater from elsewhere, so the DLLs were not in the target
    tree; the 23:20 incident was this same failure.) The fix is
    decision 14's tiny exe taken literally: `-static` on the
    MinGW/Windows build (`CMakeLists.txt`), which leaves no mapped
    image but the updater's own exe - the one file the mirror skips by
    name and the replacement renames. Verified on the real install:
    the apply lands in one second where the dynamic one never could.
    The bootstrap it forces: an install whose updater is dynamic can
    never apply an update itself, because the dynamic updater runs
    the apply - so the first static hop is done by hand (copy the
    static updater over the installed one, run the kit's apply, copy
    the static one back over the payload's), and from v0.1.4 on every
    bundle carries the static updater.
20. **Every install checks and stages by itself, and the data directory
    stops growing** (user-driven, 2026-12-21, from the 0.1.2-folder
    install's 0.1.4 apply that the 0.1.3-folder install ate): the
    update's files - the marker, the staging, the zips and the hash
    dump - stood under one shared folder (`%LOCALAPPDATA%\Mechapunk\
    update`), while the apply's target is each exe's own folder. Two
    installs sharing the data directory therefore raced: whichever
    exited first applied the shared payload to its own folder and
    cleared the marker, and the other install's staged update never
    applied. The update folder is per-install now: `update/<key>`, the
    key the first 16 hex characters of the SHA256 of the install
    folder's path (`UpdateFiles.hpp`'s `UpdateFolderKey`, and
    `UpdateDirectoryFor`), so two installs never share an update's
    files - latest.json rides along per install. And the growth goes:
    the zip and its .sha256 leave once the staging stands (the apply
    mirrors from the staging, never from the zip), the staging folder
    leaves once the apply lands (the kit's `RemoveStaging`, called by
    the updater's main after the retry holds), and the check sweeps
    the shared layout's leftovers from the root once
    (`SweepOldUpdateLayout`). What decision 20 does not change: two
    games from one install still race - the updater waits for the pid
    that spawned it, and a sibling's mapped files still block the
    mirror; single-instance is a door of its own.

## Steps

### - [x] AJ1. The save and the UI settings move to %LOCALAPPDATA% (startup, ui) [REQ-232]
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
1. A header-only helper in `app/UserData.hpp` - not `app/Startup.*`: the
   building lab does not link `Startup.cpp`, and a header keeps the helper
   out of the lab's heavy includes: the user data directory
   (`%LOCALAPPDATA%\Mechapunk`, created on first use), the default save path
   under it, and a file-under-it path for the inis. `ParseOptions` resolves
   `Options::savePath` to it; `--save` keeps overriding. `Startup.hpp`
   includes the header.
2. The one-time pickup (decision 7) in `LoadOrCreateWorld`: when the game
   would continue, the resolved save does not exist, `--save` was not given
   and the working directory holds `mechapunk-save.json`, the file moves
   to the resolved path (the directory created first) and the log says
   where from and to. A failed move logs an error and starts a new city.
3. Both overlays take the absolute ini path under the user data directory
   (`GameWindow.cpp`, `BuildingLab.cpp`), via `UserDataFile` in
   `app/UserData.hpp`.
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

### - [x] AJ2. The game knows its release version (build, ui) [REQ-233]
**Depends on:** nothing. **Save change:** no.
**Open:** root `CMakeLists.txt` (`rg -n "MECHAPUNK_VERSION" CMakeLists.txt`
- the cache variable, the bundle name), `app/GamePanels.cpp` (the City
window's rows: `rg -n "robots|speed" app/GamePanels.cpp | head`).
**Do:**
1. Root CMakeLists.txt compiles the version into the game:
   `target_compile_definitions(mechapunk PRIVATE MECHAPUNK_RELEASE_VERSION="${MECHAPUNK_VERSION}")`.
2. The City window grows a line with the version, read of the macro; the
   menu's corner line (AJ3) reads the same macro.
**Tests:** none - a define and a line.
**Check:** build, ctest; the game shows its version.

### - [x] AJ3. The main menu before any world exists (menu (new), assets) [REQ-234]
**Depends on:** AJ1 (Continue must know where the save lives), AJ2 (the
corner line shows the version). **Save change:** no.
**Open:** `app/main.cpp` (where the boot runs today), `app/Startup.hpp`
(the resolved save path), the generated splash in `tools/comfy/out/` (the
text-less cover; `assets/textures/` is where the asset copy reads),
`scripts/context_budget.py` and `docs/MODULES.md` (the module table).
**Do:**
1. Copy the chosen text-less cover to `assets/textures/splash.png` and
   commit it; the bundle's asset copy picks it up with the textures.
2. New module `menu` (`app/MainMenu.hpp`, `app/MainMenu.cpp`): the menu
   state - the splash drawn full-screen, filling the window with its ratio
   kept and cut where they differ (the user's call after seeing the
   letterbox; blur would need a shader the menu has no), Continue, New Game,
   Quit buttons, the version in a corner, and a slot for the update result
   (AJ4) that repaints when it arrives. Header-inline what a test can read;
   the module goes in `scripts/context_budget.py` and `docs/MODULES.md`.
3. `app/main.cpp` runs the menu before any world is created: Continue
   takes the boot path as today (with AJ1's pickup behind it); New Game
   with a save present shows the confirm step first - the overwrite lands
   at the next save, not at the click - and then creates a fresh world;
   Quit closes. The menu shows on a bare launch (no arguments); any
   argument skips straight to the world as today, so scripts and
   `tools/drive-game.ps1` keep working. (The plan first said "--save and
   any flag that names a save"; the wider rule is what makes `--new` alone
   and the `--look-at` and `--camera` shots work untouched - a menu in
   front of them would need a click nothing sends.)
4. `docs/PLAYER_README.md` grows the menu: what the buttons mean, that
   New Game overwrites at the next save.
**Tests:** the menu's pure parts (which button is live given "a save
exists / not", "the confirm was answered yes / no") in `layout_tests`.
**Check:** build, ctest; in the game: the menu appears, Continue enters
the city, New Game confirms and then starts empty, Quit closes; the
version sits in the corner.

### - [x] AJ4. The update check, asked from the menu (updater (new), tests) [REQ-235]
**Depends on:** AJ2, AJ3. **Save change:** no.
**Open:** `app/MainMenu.cpp` (the menu appears; the check starts there),
`sim/src/Save.cpp` (the glaze read pattern: `rg -n "glaze|json" sim/src/Save.cpp | head`),
`tests/CMakeLists.txt`, the module tables only by
`rg -n "loading-screen" docs/MODULES.md scripts/context_budget.py`.
**Do:**
1. New `app/Updater.hpp`: the pure parts, header-inline so any test can
   read them - `CompareVersions` (the `v`-tagged versions as number lists)
   and `ParseLatestRelease` (the `releases/latest` JSON: `tag_name` and
   the zip asset's `browser_download_url`, read with glaze).
2. New `app/Updater.cpp`: the check - `URLDownloadToFile` into
   `%LOCALAPPDATA%\Mechapunk\update\latest.json`, parse, compare; the
   outcome in a small result struct the menu reads each frame. Started on
   a `std::jthread` when the menu appears, once per start; every failure
   logs through spdlog and leaves the result "no update known".
    (Two corrections found while building: the function lives in **urlmon**,
    not shell32 - decision 11 named the wrong library - and glaze 8 errors
    on unknown keys by default, so the read passes
    `glz::opts{.error_on_unknown_keys = false}` or GitHub's many extra
    fields would fail the parse. Probed on the machine: the download works,
    GitHub answers a repository without releases with 404, which lands as
    any other failure - the silent answer decision 9 wants.)
3. The module "updater" (`Updater.hpp`, `Updater.cpp`) in
   `scripts/context_budget.py` and `docs/MODULES.md`.
4. `tests/UpdateVersionTests.cpp` in `layout_tests` (beside
   `RouteWalksTests.cpp` in `tests/CMakeLists.txt`): the comparison and
   the parse on hand-written JSON - newer, older, equal, a missing asset,
   malformed JSON.
**Check:** build, ctest (ContextBudget passes); in the game: against a
real newer release the menu shows the Update button while the player
reads it, with the network down the menu stays silent and the log says why.
(The menu shows a line - "Update available: Mechapunk x.y.z" - until AJ5
gives it the button that takes the update; no release exists yet, so the
line waits for the first one. The in-game check rides on AJ7's first
release.)

### - [x] AJ5. Download, verify and stage (updater, menu) [REQ-236]
**Depends on:** AJ4. **Save change:** no.
**Open:** `app/Updater.cpp` (the flow of decision 10), `app/MainMenu.cpp`
(the Update button and its status line), root `CMakeLists.txt` (the
`mechapunk` target grows `bcrypt`), `docs/PLAYER_README.md`.
**Do:**
1. The download: the zip and its `.sha256` asset into the update folder,
   `URLDownloadToFile` on the same worker; the hash checked with bcrypt
   (`BCryptHashData` over the file), a mismatch deletes both files and
   logs.
2. The stage: `tar.exe -xf` into `%LOCALAPPDATA%\Mechapunk\update\staging`,
   then the marker and the apply script with the concrete paths (the
   staging subfolder, the install folder read of the exe's own path).
3. The menu: the Update button's click starts the download, its line shows
   the state (downloading, staged - applies on the next start, failed);
   `docs/PLAYER_README.md` grows an Updating section.
**Tests:** the hash check and the staging on hand-made files (a zip and a
wrong hash) - the rest needs a real release and is checked in the game.
(Building it settled three things the plan left open: the hash check and
the staging live in a header-only `app/UpdateFiles.hpp` - like
`UserData.hpp`, so `layout_tests` tests them without linking `Updater.cpp`
- and bcrypt is linked into both the game and the test binary; `tar.exe`
runs through `CreateProcessW` on a wide line, so a user folder outside the
ANSI code page survives the extraction, though the apply script's text
paths stay narrow for cmd; and the release parse now wants the `.sha256`
asset beside the zip - an update without its hash file cannot be verified,
so a release missing either offers nothing. The `.sha256` file's format is
a contract with AJ7: the hex hash wherever it sits in the text - bare,
`hex  filename` or PowerShell's Algorithm/Hash lines - the parse takes the
first 64-character hex word.)
**Check:** build, ctest; the end-to-end run waits for the first release
(AJ7) - until then a staged folder is mirrored by hand (AJ6).

### - [x] AJ6. The launcher applies the staged update (build, ui) [REQ-237] [REQ-238]
**Depends on:** AJ5. **Save change:** no.
**Open:** root `CMakeLists.txt` (the bundle's bat generation:
`rg -n "Mechapunk.bat" CMakeLists.txt`), `docs/PLAYER_README.md`.
**Do:**
1. The generated `Mechapunk.bat` grows the apply: when the marker exists,
   call the apply script - `robocopy` the staging subfolder over the
   install folder with `/MIR /XF Mechapunk.bat /NFL /NDL /NJH /NJS`,
   clear the marker, then start the game as today. The apply script is
   written by AJ5's stage step; the bat only calls it.
2. `docs/PLAYER_README.md`: updating is optional - the menu offers it, and
   the next start through Mechapunk.bat applies it; starting
   `mechapunk.exe` directly skips the apply.
**Check:** build the bundle; stage a hand-made update (a renamed file is
enough), double-click the bat - the mirror lands, the marker clears, the
game starts; a second start without a marker behaves as today.
(Checked without the game window, per the machine rule: the bundle built
with the new bat; a robocopy probe proved `/XF` protects the bat from the
`/MIR` purge and that exit codes 0-7 are success; and a simulation staged
a hand-made update the way AJ5 stages one - a changed README, a new file,
a stale file to purge - then applied it through the script and through a
dry-run of the bat's own `if exist`/`call` block: the mirror landed, the
marker cleared, the bat's hash unchanged, and a second run behaved. The
double-click with the game starting is the player's.)

### - [x] AJ7. The publish script (scripts, docs) [REQ-241]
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
call, and AJ4/AJ5's end-to-end check rides on it.
(Two things the building settled: the script grew a `-Confirm` switch so
the ritual can run unattended once the human vouches for the version, and
the first run of it caught a PowerShell parse bug - `"$tag: ..."` reads as
a drive-qualified variable, fixed as `"${tag}: ..."`. The guards were
checked without publishing: an odd version (`0.2`) is refused before `gh`
or `cmake` run, and `gh release view v0.1.0` answers 1 while the repository
holds no releases, so the refusal cannot fire on a fresh version. The hash
file follows AJ5's contract - the hex first in the text, sha256sum-style.)

## Release ritual (once AJ1-AJ7 are done)

1. Pick the version (`MECHAPUNK_VERSION`'s next number; no file moves -
   the script passes it - unless the save format changed, which would
   bump `kCurrentSaveVersion` and `kGameVersion` instead).
2. `pwsh scripts/release.ps1 <version> "<notes>"`.
3. Players see the Update button on their menu; the update applies on
   their next start through Mechapunk.bat, if they took it.