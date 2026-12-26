# Design decisions

A durable record of the architectural and gameplay design decisions behind Mechapunk's systems - the WHY. Grouped by topic; REQ ids cross-reference the per-feature files under `docs/requirements/`. The constitution principles live in `.specify/memory/constitution.md` and are not restated here. Task provenance, process history and run measurements live in git history.

## City & generation

- **One description for sim and view (S kit-in-game, user 2026-12-07).** A building's floor plates are read by the simulation, the outside, the interiors and the robots' ways, so inside and outside always agree; the kit runs at 3.2 m floors and its street door stands at the game's lobby door, so a robot walks in through a door (REQ-092, REQ-111, REQ-113).
- **Build order and removals (user 2026-12-07).** Exteriors first, then lots, then interiors, then venue styles; the Stacked and Staggered styles are removed (REQ-109); architecture is not selectable - a style comes from the pure `StyleOf` hash, never a random draw (REQ-036, REQ-093).
- **Lots and home mix (user 2026-12-07).** Lots are of varied size and come in the same pass as the rooms; the home mix comes from the housing market, not a fixed split (REQ-121..REQ-132, REQ-130).
- **Dormitory style reserved for the seed town.** Only the seed dormitory wears `BuildingStyle::Dorm` and `StyleOf` never picks it; giving Dorm to generated dormitories shifted the economy (five failing behaviour tests), so generated dorms keep `StyleOf`'s style (REQ-125).
- **Open question.** Functional building kinds a robot can walk into (civic hall, market hall, temple/monument) would be a bigger change; undecided.

## Construction & growth

- **Growing-city start (K, user 2026-11-27).** A seed town starts as one dormitory of 4 floors, one workshop of 2 workspaces, a charging bay and a diner on the dorm's ground floor, and 30 robots; streets grow with the town - a 3x3 block of intersections at first, a ring added at the edge when plots run short (REQ-044, REQ-050).
- **Redevelopment pay-back rule (user 2026-12-07).** An owner redevelops a one-organization habitat when homes are short, the owner holds at least half the cost and the extra rent's payback beats it (REQ-143).
- **Redevelopment is transient (AI, 2026-12-19).** The new site carries the erased building's kind and no saved state moves (REQ-226..REQ-231).
- **Venue construction (V, 2026-12-12, decisions 1-7).** (1) Hall kinds (Cinema/Theater rooms) stand only in a venue building's hall, and an empty unit of a venue reopens only as its building's kind. (2) A hall kind is short when the city has fewer venue buildings of its style than `population / city.residentsPerVenue` (plus one while its halls are packed), in Cinema-then-Theater order, with no streak. (3) One venue site at a time in the whole city. (4) The owner is the `Sector::Venues` corporation owning most rooms of the kind, else the one owning most venue rooms, ties to the first in organization order, else no site. (5) The building is `BuildingKind::Venue` with a pure-function-of-id height and a `LotFor` lot, zoned with the workplaces. (6) While it rises a venue site holds only its site office; at the last floor the office closes and the plan's halls open whole, owned by the project owner. (7) Saved as `ProjectReason::VenuesShort` plus `city.residentsPerVenue{2500}`. (REQ-253..REQ-257.)

## Metro & transit

- **Metro Authority with the first line (K, user 2026-11-27).** The Metro Authority is founded with the first line and a crew room (REQ-051).
- **Car furniture follows the seat grids.** Seats end at 4400 mm and standing places at 4000 mm (not the drafted 4600) to stay on the seat grids and clear the cab wall; `metro.seatsPerCar` runs 0-30 (REQ-157).
- **Painted body, tinted glass (2026-12-19).** The train body is painted, not mirrored, and the windows are tinted glass (darkened and thickened) after the body looked like a mirror (REQ-155). Revised 2026-12-23 (user): the yellow body wears glossy car paint that shows reflections of the city, between that mirror and the plain paint; the doors and the mask keep the plain lacquer.
- **Depot spurs are not reserved.** The timetable does not reserve depot spur blocks - depot track is used only outside service (REQ-075).
- **Conservative crossing gate.** The planner's crossing gate is conservative by design: a crossing is a station of both lines or the step does not cross, and mid-line stations are not opened (denser lines would be a follow-up feature) (REQ-193).

## Economy & society

- **Money comes with the robots (K, user 2026-11-27).** Robots arrive with poor-to-rich savings, created on arrival; new banks and corporations sell shares to robots and organizations; the central bank creates money only by lending and moves its rate to keep inflation near 1% a year (REQ-046, REQ-047, REQ-052, REQ-053).
- **Crime has geography.** Gang fights need rivals to actually meet: a gang outing spends half a member's outings in one neighbourhood - own turf or, by lot, a rival's - and officers patrol venues the city was robbed in over the last hour (REQ-012, REQ-013).

## Businesses

Original plan (with the user, 2026-12-12, decisions 1-10):

1. Businesses are the corporations of `Sector::Venues` and `Sector::Industry`; housing, utilities, transit, banks and City Hall stay as they are.
2. Founders are robots: a robot founds a business with its own credits and savings plus a bank loan for the rest when the bank lets it borrow, and holds all the shares (10 credits a share).
3. Owner-manager: the founder leaves its job and works in its business's first room at its old job level, and never takes another job while the business is open; if it dies its shares go to its heir and the business goes on. *(Not built - see adjusted.)*
4. Growth by profit, not size: each business keeps `profitAverage`, a running average of its nightly profit; when a unit opens it goes by a founding chance to a new business, else to the open business of the sector with the highest `profitAverage` per room, else to a founder, else to the sector's richest. *(The profit-based opening is not built - see adjusted.)*
5. Decline: a business counting losing nights (`lossNights`) closes its worst room at `closeAfterLossNights` with a loan standing, then halves `lossNights`. *(Deferred - see adjusted.)*
6. Founding capital: a venue business needs `venueCapital` (600), an industry business `industryCapital` (2500); a robot founds one when credits plus savings minus half comfortable savings plus its loan reach the capital, and of those who can, the richest founds. *(The eligibility list is not built - see adjusted.)*
7. Winding up: a business owning no open room and no building under construction is wound up the night after - its loan paid or written off, its credits paid out to its owners, the husk kept.
8. Names: a new business is named from its founder or from word lists; industry names end in an industry word. *(Not built - see adjusted.)*
9. Start spread: generation founds chains for a third of each kind's venues; every other room gets an independent business. *(Replaced - see adjusted.)*
10. Save: Organization gains founder, foundedAt, closedAt, profitAverage and lossNights; settings gain the business group; one bump. *(Landed at v83; no BusinessSettings group - see adjusted.)*

Adjusted build (with the user, 2026-12-15; the adjusted build wins where the two differ, decisions 1-9):

1. Every newly opened venue room goes to a founder robot; the fallback is the debt-free venue firm with the most spare credits, else the unit stays empty; there is no `foundingPercent` split.
2. Founders expand their firms: a founder who already owns an open venue firm adds the new room to it, with no new firm and no cap; the `RunsOwnVenue` exclusion is dropped from the founder draw - `RunsOwnVenue` itself survives as the firing guard: an owner can never be fired from its venue (REQ-249).
3. One founder per venue room at the start: every affordable room of a new city gets a random robot founder; unaffordable rooms fall back to chains, else stay empty.
4. Founders start junior (`jobLevel = 0`).
5. `profitAverage` and `lossNights` are saved and updated now but never read - groundwork for a future business-analysis function.
6. The decline rule is deferred: a loss streak counts `lossNights` but never closes a room yet.
7. No `BusinessSettings` config group: nothing reads the fields yet, so no settings are added.
8. All five saved fields land, and wind-up keeps the husk: a wound-up firm stays in `economy.organizations`, closed, its loan paid or written off and its credits paid out; it is never erased.
9. Save v83 (oldest v83, game version 0.83.0), new fixture, no migration. *(REQ-183..REQ-189.)*

## Robots & life

- **Items stay, phase 2 re-planned (P, user 2026-12-07).** Keep the items; do not finish the old steps P3-P13. Items belong to a much later, larger plan - how they are produced and distributed (factories and workshops making them, transport, stores' stock, robots buying, using, wearing out and throwing them away; belongings may become selectable). The re-plan waits for the city's buildings and rooms to settle. Phase 1 stays in place: created, saved and loaded, nothing reads them (REQ-102..REQ-108, REQ-263).
- **The wardrobe's tables live in the simulation (AR2, 2026-12-25).** A robot's look is drawn from fixed tables - 77 designs (34 body parts, 43 garments), 19 suits and 64 outfits, of which 60 are for new robots, the clear raincoat's four left out until the engine can draw see-through crowds (research.md R10) - hardcoded in the `wardrobe` module because the headless runner has no assets, and filled from the export's `parts.json` (R11). A body part fills a body slot and carries the style of that slot; a garment fills no slot and carries no style, so `Design.slot` and `Design.style` are optional. A robot's look is drawn from a generator of its own, `Pcg32::FromSeed(seed, 12 + robotId)`, so the same seed and id always give the same look, a look depends on no robot that arrived before it, and no existing draw moves (R12). A suit whose hat or hood hides the hair comes without hair (R13). The design is not saved yet: `Item.design` is skipped in the save, and REQ-279 (AR3) gives saved items their designs and raises the save version to 84. (REQ-278.)
- **Robot parts have a format of their own, one crowd a part (AR1, 2026-12-25).** A part and fit is an instanced crowd with the same stand-in body and level errors as every other, so all parts of a robot take the same level without a change in NEE. The four movements come from the CC0 libraries, moved onto the robots' skeleton by the model's own scripts; skirts and coats share one simulated motion per clip (REQ-277).
- **Batched needs update (E, level of detail).** Needs update every 30 minutes for every robot, with effects written per ten minutes and `kPeriodScale` (3) multiplying them, so day totals stay equal and the sim runs faster (REQ-089..REQ-091).

## View & rendering

- **The asset viewer grows from the lab (W, 2026-12-12, decisions 1-5).** (1) One program: the lab grows the viewer, the executable keeps its name and its window is titled "Mechapunk lab", with Building the first and default asset. (2) Each asset - Prop, Robot, Metro car, sculta model - is shown alone on the lab's ground with its generation options. (3) A "Parts" list under the options shows what an asset is made of: draw count, bounding-box size and one line per draw. (4) Geometry is apart from drawing: plain draws in meters come from `app/AssetDraws.hpp/.cpp` in the layout library, with tests, and the lab only turns them into batches. (5) Choosing an asset re-aims the orbit camera at the middle of its bounding box at 2.5 times its largest side. (REQ-258..REQ-261.)
- **The graphics settings menu (user 2026-12-23).** The look is a preference, not game state: one `RenderSettings` collection, stored in `%LOCALAPPDATA%\Mechapunk\render-settings.json` (a missing or hand-edited file loads the shipped defaults clamped into the exposed ranges), and reaches nothing of the WorldState - the simulation runs identically whatever the settings (REQ-264..REQ-266). The menu exposes the SSR on/off, reach, step size and step count, the shadow resolution (the point-light resolution follows as a quarter), the bloom strength, threshold and radius, and the tone mapping operator and exposure; the SSR thickness and the roughness band stay hidden at their tuned defaults. SSR steps are pixels, so very high window resolutions need a larger step size or step count to cover the screen - the menu's explanatory line says so instead of any automatic adaptation. Entry points: the pause menu's Settings and the main menu's Settings button - the menu has no renderer, so what it saves takes effect from the session that follows. The Display collapsing header keeps only the draw statistics; its exposure, tone mapping and bloom controls moved into the settings.
- **Settings are saved, not stored as they change (user 2026-12-23).** The settings are a screen with Save and Cancel, replacing the store-on-change of the first version: the screen edits a draft, Save makes it the committed collection and writes the file, Cancel, Esc or closing the window drops it, and Reset to defaults is one more edit that Cancel undoes. In the main menu the screen takes the buttons' place instead of floating over them. `main` owns the one instance, so values whose write failed still hold for the run. (REQ-267; the design is in `specs/002-pause-settings-screens/`.)
- **Esc opens a pause menu (user 2026-12-23).** Esc no longer closes the game: with anything selected it clears the selection, and with nothing selected it pauses the city and opens Continue, Settings and the exits. The settings there replace the floating window, the City window's Graphics button and F2. Nothing dims the city and the panels hide, so a change of the look shows on the whole view; only the settings controls have a translucent backing, to stay readable. An exit saves while the simulation still stands, so a failed save returns to the menu with the error instead of losing the city. (REQ-268.)
- **Back to the main menu in the same process (user 2026-12-23).** Exit to main menu ends the game object and shows the menu again rather than restarting the program, so nothing loads twice and an update's download goes on. One menu object serves the run, while its overlay and splash live only as long as it is shown. The next city's options come from the launch's and the menu's choice alone, never from the city before. Should a second renderer in one process ever prove unsound, restarting the program is the fallback. (REQ-269.)
- **Buildings are made simpler as a whole, at three levels (user 2026-12-26).** What made large cities slow was the number of draws, about 24,000 batches of small pieces and most of them again for each shadow layer, before the number of triangles. (1) A building is full nearby, without trim from 110 m and a simple form from 440 m; no piece has levels of its own. (2) The simple form comes from the building's plan: boxes with shared facade tiles, photographed from the real pieces by `mechapunk-facade-bake` and shipped with the game, joined by material in districts of 400 m. A picture of its own for each building was refused: over 1 GB, and made again after every change. (3) Every pane keeps its own room and light at every level; a tile's sample rooms made whole buildings dim. (4) Shadows are drawn in every picture. Keeping far shadow maps for several pictures was refused: the picture that draws them again would stutter, and shadows would lag at high speed. (5) Larger batches for all pieces, or culling them on the graphics card, were left out: the levels alone reach the limits, without a change to NEE. (6) A new or removed metro depot draws the whole metro again, about 70 ms; it happens once a line, so it stays (user 2026-12-26). (REQ-285..REQ-291; the design and numbers are in `specs/005-building-lod/` and `requirements/building-levels.md`.)

## Shell & delivery

Delivery and the self-updating game (AJ, 2026-12-20/21):

1. **itch.io is out** - its content rules target mass-produced AI pages; GitHub Releases hosts the zips (free, an API, the repository already public).
2. **A main menu comes first** - splash, Continue, New Game and an optional Update live before any world, and give the update check its idle seconds.
3. **New Game confirms, then overwrites** at the next save; no save slots.
4. **The splash is the text-less cover art already in the repo** (`assets/textures/splash.png`).
5. **The save and the UI settings move** to `%LOCALAPPDATA%\Mechapunk`; `--save` keeps overriding; the install folder then holds game files only, which is what makes mirroring it safe (REQ-232).
6. **No save-format change** - the save version stays 83 and `kGameVersion` stays 0.83.0; only the files move.
7. **The one-time pickup moves, it does not copy** the working-directory save - one source of truth beats two diverging copies (REQ-232).
8. **Two versions, two jobs** - `kGameVersion` is the save-compatibility marker and moves only with `kCurrentSaveVersion`; `MECHAPUNK_VERSION` is the release version, compiled in and shown in the menu (REQ-233).
9. **The check** runs once a start, from the menu, on a worker: `releases/latest` parsed with glaze and compared component-wise; failures are silent and logged (REQ-235).
10. **The update flow** - download the zip and its `.sha256`, verify with the tree's own SHA256, extract with miniz, stage and write a marker; the apply happens at a clean exit through a tiny updater exe that waits for the spawning pid, mirrors the staging over the install folder and clears the marker; no relaunch, and a crash spawns nothing (REQ-236, REQ-237).
11. **Windows built-ins only** - the original download/hash/extract shape (`URLDownloadToFile`, bcrypt, `tar.exe`); superseded by decisions 14-15.
12. **Publishing** - `scripts/release.ps1` reconfigures with the version, builds the bundle, hashes the zip and `gh release create`s the tag; the version number and the notes stay human (REQ-241).
13. **Out of scope** - delta patching, code signing, Linux and macOS bundles, beta channels, winget manifests, an automatic relaunch after the apply, save slots, and moving the F12 screenshots.
14. **The libraries move off the Windows built-ins** - no `windows.h`, bcrypt or urlmon in game code and no `.bat`/`.cmd` scripts; miniz (conan) extracts the zip and the apply becomes a tiny compiled updater exe.
15. **The download moves in-process** - libcurl (conan, 8.24.0) linked in-process, with Schannel (the OS' own TLS and cert store) on Windows and openssl elsewhere; a `conanfile.py` branches on `settings.os` (REQ-236).
16. **The updater updates itself** - after the mirror, `ReplaceOwnUpdater` renames the running exe aside, copies the payload's over its path, removes the old and lets the process exit from the renamed image; any failure renames the old back, so the install never loses its updater (REQ-238).
17. **The menu warns before Continue on another version's save** - `ReadSaveStanding` reads the version from the save's head and the menu offers start-the-new-city or stay (REQ-240).
18. **The apply retries before it gives up** - `ApplyWithRetry`, five attempts two seconds apart, because a transient lock right after the extraction's bulk write once cost a whole launch-and-quit cycle; the game's log rotates under the user's data directory (REQ-237).
19. **The updater links statically** - `-static` on the MinGW/Windows build, because a dynamic updater maps `libc++.dll` and `libunwind.dll` from the install folder it mirrors onto and a mapped image cannot be overwritten; the first static hop is manual and from v0.1.4 every bundle carries the static updater (REQ-238).
20. **Every install checks and stages by itself** - the update folder is per-install (`update/<key>`, the key the first 16 hex of the SHA256 of the install path), and zips, staging and the shared layout's leftovers are cleaned so the data directory stops growing; single-instance is still a door of its own (two games from one install race) (REQ-239).

Loading screen and boot (AB, AC, AH):

- **The world load runs on a worker thread** while the main thread keeps the loading screen alive and responsive; the renderer and city view stay on the main thread (GL-bound), so backgrounding keeps the window moving but does not shorten the wall-clock start (REQ-198..REQ-201).
- **Boot assets load async** through NEE's `AsyncAssetLoader`; out of scope by design: moving CityView's massing off the main thread (it builds GL meshes), async UI fonts, and Cancel/re-pick (REQ-219..REQ-225).

## Testing & tooling

- **Staged, seed-independent test methodology (Z).** Staged tests build a tiny 3x3 world by hand and run rules at 100% settings on seeds 1-10, seed-independent; population tests run several seeds and check totals, so one unlucky town cannot fail them and one lucky town cannot hide a broken rule; the functional suite holds generation and growth claims on seeds 1-20, each needing 20 of 20 (REQ-177, REQ-179, REQ-182).
