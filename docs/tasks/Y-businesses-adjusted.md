# Task Y, adjusted: the venue-business work of 2026-12-15

Status: built 2026-12-15 — the five steps below are done, at save v83
(commits `5bbb899`, `7d94a60`, `519c37a`, `03f08ad` and the step-5 test
rework). This adjusts `Y-businesses.md` to what is built today (commit
`5f5d4a8`, "Venues belong to many small firms that robots found and wind up")
and to the user's decisions. Where the two files differ, this one wins; the
decisions are listed below. What was adjusted and deferred against the
original plan is recorded in `Y-businesses.md`.

## Decisions (2026-12-12 and 2026-12-15, with the user)

1. **Every new venue goes to a founder.** 100% of newly opened venue rooms go
   to a founder robot; the fallback is the debt-free venue firm with the most
   spare credits, and when there is none the unit stays empty. Task Y's 60/40
   `foundingPercent` split is not built.
2. **Founders expand their firms.** A founder who already owns an open venue
   firm adds the new room to that existing firm: no new firm, no cap. The
   `RunsOwnVenue` exclusion in `ChooseVenueOwner` is dropped.
3. **One founder per venue room at the start.** Each affordable venue room of
   a new city gets a random robot founder; rooms nobody can afford fall back
   to the chains (the debt-free firm with the most spare credits), else stay
   empty. The current "up to three chains per kind" spread is replaced.
4. **Founders start junior:** `jobLevel = 0`, the current `FoundVenueFirm`
   behavior.
5. **`profitAverage` and `lossNights` are saved and updated now but never
   read** — groundwork for a future analysis function for businesses.
6. **Task Y's decline rule is deferred:** a loss streak counts `lossNights`
   but never closes a room yet.
7. **No `BusinessSettings` config group** (Task Y step Y1 item 2): nothing
   reads the fields yet, so no settings are added.
8. **All five saved fields** per Task Y: `founder`, `foundedAt`, `closedAt`,
   `profitAverage`, `lossNights`. Wind-up keeps the husk: a wound-up firm
   stays in `economy.organizations` with `closedAt` set, its owners cleared
   and its credits paid out; it is never erased.
9. **Save v83** (oldest v83, game version 0.83.0), new fixture
   `v83-city.json`, no migration (guide, rule 3).

## The nightly profit

In `SettleEconomy`, after `RunCityHall()` / `SetPolicyRate()` (so taxes are
booked into `today.taxes`) and before the dividend step, for every open
business:

    profit = revenue - (wages + supplies + upkeep + rent + taxes)
    profitAverage = (profitAverage * 6 + profit) / 7
    lossNights = profit < 0 ? lossNights + 1 : 0

The dividend step's own profit formula (which omits taxes) stays as it is.
Nothing reads `profitAverage` or `lossNights` yet.

New helpers, declared in `Economy.hpp` and defined in `Economy.cpp`:
`IsOpen(const Organization&)` (`closedAt == 0`; it coexists with the existing
`IsOpen(const VenueRules&, minuteOfDay)` overload) and `IsBusiness(const
Organization&)` (a Corporation of `Sector::Venues` or `Sector::Industry`).
Every organization-choice loop in the venue-firm code skips closed
organizations.

## Steps

Five steps. Each ends with the build (`cmake --build build/build/Release`),
ctest (`ctest --test-dir build/build/Release -j 8 -LE functional`), the quick
run (`build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6
--quiet`) and a commit pushed to `master`. Money must add up. The user's WIP
(`docs/tasks/S6-inside-view.md`, `.zed/`) is never committed. Steps 1–4
regenerate the save fixture, because they change saved bytes or behavior.

### Step 1. Business records, nightly profit, save v83 [REQ-183] [REQ-184] [REQ-189]

- `sim/include/mechapunk/sim/Economy.hpp`: `Organization` gains `EntityId
  founder`, `Tick foundedAt{}`, `Tick closedAt{}` (0 = open),
  `std::int64_t profitAverage{}` and `std::uint32_t lossNights{}`, after
  `payPercent` and before `today`/`yesterday`, each with a comment (glz
  auto-reflects the struct; field order is the JSON key order, and the
  version bump covers the format change). Declare `IsOpen` and `IsBusiness`.
- `sim/src/Economy.cpp`: define the two helpers.
- `sim/src/Settlement.cpp`: the profit update above, inserted after
  `RunCityHall()` / `SetPolicyRate()` and before the dividend step.
- `sim/include/mechapunk/sim/Save.hpp`: 82 → 83 (`kCurrentSaveVersion`,
  `kOldestSupportedSaveVersion`), `kGameVersion` "0.83.0".
- Fixture: regenerate with
  `mechapunk-sim --seed 11 --robots 100 --minutes 28440 --save tests/fixtures/saves/v83-city.json`,
  delete the v82 fixture, update `tests/fixtures/saves/README.md` (the table
  row and the version paragraph) and `tests/SaveFixtureTests.cpp` (the
  fixture path).
- Test: `Economy.ProfitAverageFollowsTheBooks` in `tests/EconomyTests.cpp`,
  following `SaversEarnInterest`: run to just before midnight, hand-set a
  business's book, `FromState`, `RunFor(1)`. Zero
  `settings.economy.profitTaxPercent` first so taxes do not blur the
  arithmetic (23:59 books no venue revenue, so the hand-set book survives to
  settlement). Assert the average and the loss count for a winning and a
  losing night.
- Check: build, ctest, quick run.

### Step 2. Founders expand their firms [REQ-185] [REQ-186]

- `sim/src/VenueFirms.cpp`: drop the `RunsOwnVenue(robot)` exclusion in
  `ChooseVenueOwner`; the firm-fallback loop skips closed firms (`IsOpen`);
  `FoundVenueFirm` adds the room to the founder's existing open venue firm
  when it has one, and founds a new firm (junior, `jobLevel = 0`) only when it
  does not.
- Rework the `tests/VenueFirmsTests.cpp` assertions the change breaks.
- Check: build, ctest, quick run, fixture regeneration.

### Step 3. One founder per venue room at the start [REQ-187]

- `sim/src/Founding.cpp` (the venue spread): every venue room gets a random
  robot founder that can afford its capital — robots already hold their
  starting credits and a job when `FoundEconomy` runs — and a founder who
  already holds a firm from an earlier room adds the room to it. Unaffordable
  rooms fall back to the debt-free firm with the most spare credits, else stay
  empty. The founding accounting stays consistent (the founder pays the
  capital; the emissions are as today).
- Regenerate the fixture; update `tests/SaveFixtureTests.cpp` assertions if
  the 20-day town changed.
- Check: build, ctest, quick run.

### Step 4. Wind-up keeps the husk [REQ-188]

- `sim/src/VenueFirms.cpp` `WindUpVenueFirms`: set `closedAt`, clear the
  owners, pay the remaining credits out, and keep the organization — drop the
  `std::erase_if`. The husk stays valid: `CloseUnit` turns rooms into
  `VacantStore` and keeps the owner, and the idle detection counts only
  `IsVenue` rooms.
- Rework the wind-up assertions in `tests/VenueFirmsTests.cpp` (the firm
  stays, closed).
- Check: build, ctest, quick run, fixture regeneration.

### Step 5. Test rework, context budget, and the record

- Rework `tests/VenueFirmsTests.cpp` as a whole to the adjusted behavior:
  `ANewCitySpreadsItsVenuesOverManyFirms` becomes the founder-per-venue start
  check (the old "at most two per firm" assertion is gone), and the file gains
  coverage for founder expansion and for the wound-up husk.
- `python scripts/context_budget.py` must pass (ctest runs it too).
- Record in `docs/tasks/Y-businesses.md` what was adjusted and deferred (the
  decline rule, `BusinessSettings`, `foundingPercent`).
- Check: build, ctest, quick run.