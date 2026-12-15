# Task Y: businesses that are born, grow and die

Status: the venue part was built 2026-12-15 in adjusted form — the five steps
of `Y-businesses-adjusted.md`, at save v83. The rest is still planned.
Takeovers are a later task. What was adjusted and deferred is recorded at the
end of this file.

## What and why

Today the venue businesses are fixed at the start: `FoundEconomy` (Founding.cpp)
founds up to three chains per venue kind, and `OpenUnit` (Units.cpp) gives
every venue that opens later to the chain with the most venues of its kind.
The biggest keeps getting bigger, no venue business is founded later, and
none ever closes: a chain whose venues all shut stays forever with nothing.
Industry is the same, except that `EmployerForNewWorkplace` founds a new
corporation when every existing one is full.

The real-city dynamic: most new shops and bars are opened by someone with
savings and a loan. A business that earns well opens more places and becomes
a chain. One that loses money for long closes its worst places and, when it
has none left, is wound up: its debts are settled from what it has, the
lender writes off the rest, and the owners get what remains. Owning a
business is part of a robot's life: the founder runs it.

## Decisions (2026-12-12, with the user)

1. **Businesses** are the corporations of `Sector::Venues` and
   `Sector::Industry`. Housing, utilities, transit, banks and City Hall stay
   as they are.
2. **Founders are robots.** A robot founds a business with its own credits
   and savings, plus a bank loan for the rest when the bank lets it borrow
   (`MayBorrow`). It holds all the shares (10 credits a share, as
   `SellShares`).
3. **Owner-manager.** The founder leaves its job and works in its business's
   first room (`Robot::workspace`), at its old job level. While the business
   is open, it never takes another job. If it dies, its shares go to its heir
   (`Bequeath`, as now) and the business goes on without it.
4. **Growth by profit, not size.** Each business keeps `profitAverage`, a
   running average of its nightly profit:
   `avg = (avg * 6 + profit) / 7`, where profit is revenue minus wages,
   supplies, upkeep, rent and taxes, as Settlement.cpp computes it. When a
   unit opens:
   - with probability `business.foundingPercent` (60), it goes to a new
     business founded by a robot who can afford it (decision 6);
   - otherwise, or when no robot can, it goes to the open business of the
     sector with the highest `profitAverage` per room it owns, among those
     with `profitAverage > 0`, no loan, and `credits >= openingCost`;
   - with no such business, to a founder after all; with none of those
     either, to the business of the sector with the most credits.

   Ties go to the lowest id.
5. **Decline.** A business whose nightly profit is negative counts
   `lossNights`; a profitable night sets it to 0. At `business.closeAfterLossNights`
   (30) with a loan standing, it closes its worst room: the venue with the
   fewest visits, or the workspace with the fewest staff (`CloseUnit`). Then
   `lossNights` is halved. Quiet venues and empty workspaces still close as
   now.
6. **Founding capital.** A venue business needs `business.venueCapital`
   (600) credits, an industry business `business.industryCapital` (2500).
   A robot can found one when its credits plus savings, minus
   `economy.comfortableSavings / 2`, plus what its bank would lend it, reach
   the capital. It must not be an officer, not in a gang, have a home, and
   not run an open business already. Of those who can, the richest founds;
   ties go to the lowest id.
7. **Winding up.** A business that owns no open room (only vacant units or
   nothing) and no building under construction is wound up the night after:
   - its loan is paid from its credits, and the rest is written off
     (`state_.today.writtenOff`, as `Bequeath` does);
   - its remaining credits are paid out to its owners by shares;
   - its owners are cleared and `closedAt` is set.

   The organization stays in `economy.organizations` (history, chronicle,
   links). It is closed and never chosen again. Its vacant rooms keep it as
   owner until they reopen.
8. **Names.** A new business is named from its founder or from word lists
   (`BusinessName`, step Y2). Industry names end in an industry word.
9. **At the start**, generation founds its chains as now, but only for a third
   of each kind's venues. Every other venue room gets an independent
   business founded by a robot as in decision 6 (capital from its starting
   money; skipped when nobody can afford it, and then the room goes to a
   chain).
10. **Save.** Organization gains `founder`, `foundedAt`, `closedAt`,
    `profitAverage` and `lossNights`; settings gain the `business` group.
    One bump, v81, in Y1.

## Steps

Each step: build, ctest, the step's check, commit and push with the step ticked.
Every sim step runs the quick run (`--seed 1 --robots 2000 --days 6 --quiet`), and
money must add up.

### - [ ] Y1. Business records and settings (saves, settlement)
**Depends on:** task X done. **Save change:** yes, v81.
**Open:** `sim/include/mechapunk/sim/Economy.hpp` (`struct Organization`),
`sim/include/mechapunk/sim/Settings.hpp` (`struct EconomySettings` and the settings
root: `rg -n "struct .*Settings|EconomySettings economy" sim/include/mechapunk/sim/Settings.hpp`),
`sim/src/Settlement.cpp` (`SettleEconomy`), `Save.hpp`.
**Do:**
1. `Organization`: `EntityId founder;`, `Tick foundedAt{};`, `Tick closedAt{};` (0 =
   open), `std::int64_t profitAverage{};`, `std::uint32_t lossNights{};`, each with a
   comment. Add `[[nodiscard]] bool IsOpen(const Organization&) noexcept` (closedAt == 0)
   and `[[nodiscard]] bool IsBusiness(const Organization&) noexcept` (a Corporation of
   Venues or Industry).
2. Settings: a `BusinessSettings business` group with `foundingPercent{60}` (0-100),
   `venueCapital{600}` (50-100000), `industryCapital{2500}` (100-1000000),
   `closeAfterLossNights{30}` (1-365). Add them wherever the other groups' ranges are
   validated and listed. Follow `EconomySettings`'s pattern.
3. `SettleEconomy`, after the employers' pay step: for each business, profit =
   today's revenue - (wages + supplies + upkeep + rent + taxes). Update
   `profitAverage` and `lossNights` per decisions 4 and 5. Nothing reads them yet.
4. Save v81, oldest v81, game version 0.81.0, new fixture (guide, rule 3).
**Tests:** `Economy.ProfitAverageFollowsTheBooks`: one settlement with a known
revenue and wages gives the expected average and loss count.
**Check:** build, ctest, the quick run.

### - [ ] Y2. Business names (business-names, new module)
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/Venues.hpp` (`VenueNames`), `sim/src/Founding.cpp`'s
`ChainKind` and name lists (`rg -n "ChainKind|kChainNames" -A 12 sim/src/Founding.cpp`) for the tone,
`sim/include/mechapunk/sim/Random.hpp` (`Pcg32`), `sim/CMakeLists.txt`.
**Do:** new `sim/include/mechapunk/sim/BusinessNames.hpp` and `sim/src/BusinessNames.cpp`:
`[[nodiscard]] std::string BusinessName(Sector sector, RoomKind kind, std::string_view founder, Pcg32& random);`
- Half the time, `"<founder's last word>'s <kind word>"` ("Rook's Diner").
- Otherwise `"<adjective> <noun> <kind word>"` from lists of at least 24
  adjectives and 24 nouns, in the cyberpunk tone of the existing names.
- Kind words: one list per venue kind (at least 3 words each, e.g. Bar:
  "Bar", "Tavern", "Lounge"). Industry: "Works", "Fabrication", "Systems",
  "Labs", "Industries", "Assembly".

Exactly two draws from `random`, so callers can count them. Add the module to
`context_budget.py` and `docs/MODULES.md`.
**Tests:** `BusinessNames.SameDrawsSameName`, and 200 names for one kind give at
least 100 different names.
**Check:** build, ctest.

### - [ ] Y3. A robot founds a business (businesses, new module)
**Depends on:** Y1, Y2. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/World.hpp` (`rg -n "SellShares|Lend|MayBorrow|Withdraw|IndexEconomy|EmployerForNewWorkplace" sim/include/mechapunk/sim/World.hpp`),
`sim/src/Corporations.cpp` (a model of founding), `sim/src/Money.cpp` (`Lend`, `MayBorrow`,
`Withdraw`, `Pay`), `BusinessNames.hpp`, `sim/CMakeLists.txt`.
**Do:** new `sim/src/Businesses.cpp` (and a `businesses` module), `World` members
declared in World.hpp:
1. `std::int64_t CapitalFor(Sector sector) const`: decision 6's capital.
2. `Robot* FounderFor(Sector sector)`: decision 6's candidate, or null.
3. `EntityId FoundBusiness(Robot& founder, Sector sector, RoomKind kind)`:
   - allocate the organization (Corporation, sector, `founder`, `foundedAt`
     = now, `bank` = the founder's bank, name = `BusinessName(..., state_.random)`);
   - the founder pays the capital: credits first, then `Withdraw` from its
     savings down to half `comfortableSavings`, then `Lend` to the founder
     for the rest;
   - it gets shares = capital / 10;
   - `IndexEconomy()`; emit `EventKind::CorporationFounded` with
     `.robot = founder.id`.

   The job is not set here (Y4 does that once the room exists).
**Tests:** `Businesses.AFounderPaysForItsBusiness`: a robot with enough credits
founds one; its credits drop by the capital, the business holds it and has one
owner. Money adds up (the economy's money invariant).
**Check:** build, ctest, the quick run (nothing calls it yet; same output as before).

### - [ ] Y4. Who opens a venue (units, businesses)
**Depends on:** Y3. **Save change:** no.
**Open:** `sim/src/Units.cpp` (`OpenUnit`), `sim/src/Businesses.cpp`, `World.hpp` (its
declarations), `sim/src/Careers.cpp` (`rg -n "workspace =|jobLevel" sim/src/Careers.cpp`: how a
robot is hired).
**Do:**
1. `EntityId World::OwnerForNewUnit(RoomKind kind)` in Businesses.cpp:
   decision 4 for `Sector::Venues`, with one `state_.random.UniformInt(1, 100)`
   draw for the founding chance. It founds the business when a founder wins.
   It returns the owner, plus the founder (or none) through an out parameter.
2. `OpenUnit` uses it for venue kinds, in place of "the chain with most
   venues". When a founder won, after the room is set up:
   - the founder takes the room as its job (`workspace`, `commuteAt`
     planned as a hire does, keeping its `jobLevel`);
   - it leaves its old job first, as `CloseUnit` lays a robot off (without
     the LostJob memory).
3. Every choice of an owner skips closed organizations (`IsOpen`).
**Tests:** `Businesses.NewVenuesGoToManyOwners`: a 2000 robot city run 20 days
has more venue businesses than at the start, and at least one founded by a
robot who now works in it. Money adds up.
**Check:** build, ctest, the quick run. Write down in this file how many
businesses were founded in 6 days.

### - [ ] Y5. Who builds a workplace (corporations)
**Depends on:** Y4. **Save change:** no.
**Open:** `sim/src/Corporations.cpp`, `sim/src/Businesses.cpp`, `World.hpp`.
**Do:** `EmployerForNewWorkplace`: when `workplacesPerCorporation` is 0 or every
industry business is full, it calls decision 4 for `Sector::Industry` (through
`OwnerForNewUnit`'s sector logic: split it into `OwnerFor(Sector, RoomKind)`).
The old share-selling founding stays as the last fallback only when no
robot can found and no business qualifies. A founder of an industry business
takes a job in the new workplace when the site finishes. Until then it keeps
its job: store nothing new; the construction finish step looks up
`founder` of the owner and hires it into the first workspace room.
**Tests:** `Businesses.RobotsFoundIndustry`: in a growing town
(`TownSettings`, 300 days), at least one industry business has a robot
founder. **Check:** build, ctest, `--town --days 300 --quiet`.

### - [ ] Y6. Losing businesses close and are wound up (businesses, settlement)
**Depends on:** Y4. **Save change:** no.
**Open:** `sim/src/Businesses.cpp`, `sim/src/Settlement.cpp`, `sim/src/Property.cpp`
(`Bequeath`'s write-off), `sim/src/Units.cpp` (`CloseUnit`), `World.hpp`.
**Do:**
1. `void World::ReviewBusinesses()`, called nightly right after
   `SettleEconomy`:
   - decision 5's closing of the worst room;
   - decision 7's winding up, using `IsUnderConstruction` for the building
     rule.
2. Emit a new `EventKind::BusinessClosed` (`.account` = the business, `.robot` =
   its founder) and count `state_.today.businessesClosed` (a new daily counter,
   next to `venuesClosed`). A founder who is alive remembers it
   (`MemoryKind::BusinessFailed`, new).
3. If the event or memory enums are saved by name, add their names where the
   others are listed.
**Tests:** `Businesses.AnEmptyBusinessIsWoundUp`: a business whose only room is
closed is wound up the next night; its loan is written off, its credits go to
its owners, money adds up. `Businesses.LossesCloseTheWorstRoom`.
**Check:** build, ctest, the quick run.

### - [ ] Y7. Owner-managers stay (careers)
**Depends on:** Y4. **Save change:** no.
**Open:** `sim/src/Careers.cpp` (`ReviewJobs`, `OpeningsFor`), `Economy.hpp`.
**Do:** a robot who is `founder` of an open business and works in a room that
business owns is never moved to another job by `ReviewJobs`. Give
`World` a `RunsBusiness(const Robot&)` helper, using an index built in
`IndexEconomy`.
**Tests:** `Businesses.OwnerManagersKeepTheirJob` over 20 days.
**Check:** build, ctest, the quick run.

### - [ ] Y8. Independents at the start (founding)
**Depends on:** Y4. **Save change:** no.
**Open:** `sim/src/Founding.cpp` (`rg -n "Venues: up to three chains" -A 30 sim/src/Founding.cpp`),
`sim/src/Businesses.cpp`.
**Do:** decision 9. The chains take every third venue room of a kind (index % 3
== 0). Each other room gets `FounderFor(Venues)`, then `FoundBusiness` and the
owner-manager job as in Y4, after the robots have their starting money. When
nobody can afford it, the room goes to the chains as now.
**Tests:** `Businesses.ACityStartsWithManyVenueOwners`: seed 1, 2000 robots, at
least 20 venue businesses at the start. Re-pick seeds of seed-dependent tests by
sweep. **Check:** build, ctest, the quick run.

### - [ ] Y9. Businesses in the inspector, statistics and chronicle (inspector, statistics, chronicle)
**Depends on:** Y6. **Save change:** no.
**Open:** the organization page (`rg -n "DrawOrganization" app`), `app/OrganizationLists.cpp`,
`app/Statistics.cpp` (the economy tab), `app/ChronicleLists.cpp` (event texts).
**Do:** the organization page shows the founder (a link), founded and closed
dates, and "closed" for a wound-up business. The organization list can hide
closed ones (on by default). Statistics shows businesses open and founded or
closed today. The chronicle has texts for founding by a robot and for
`BusinessClosed`.
**Tests:** `OrganizationListsTests` for the closed filter. **Check:** build, ctest.
The user looks in the game.

### - [ ] Y10. Balance (businesses)
**Depends on:** Y5-Y8. **Save change:** no.
**Do:** run `--seed 1 --robots 10000 --days 40 --quiet` and `--town --days 600 --quiet`.
Write down in this file the number of open businesses per sector on days 1,
10, 20 and 40, founded and closed in total, and the day-40 `economy:` line.
Healthy means:
- open businesses neither run away (more than one per 3 venue rooms) nor die
  out;
- closings happen;
- money adds up.

If not, tune only the four `business` settings (one at a time, written down
here), never the rules.
**Check:** the runs above.

## What was built 2026-12-15, and what was adjusted

The venue businesses were built in adjusted form — the five steps of
`Y-businesses-adjusted.md` (commits `5bbb899`, `7d94a60`, `519c37a`,
`03f08ad`, and the test rework that follows) — at save v83, not v81. Where
this file and the adjusted one differ, the adjusted one wins. Adjusted and
deferred:

- **`foundingPercent` is not built.** Every newly opened venue room goes to a
  founder robot; the fallback is the debt-free venue firm with the most spare
  credits, else the unit stays empty. Decision 4's profit-based opening and
  decision 6's eligibility list (officer, gang, home) are not built either:
  a founder qualifies by resting, being debt-free and holding the capital
  beyond its pocket money, and the capital is the room's own (`CapitalFor`),
  not a flat `venueCapital`.
- **`BusinessSettings` is not added** (step Y1 item 2): nothing reads
  `profitAverage` or `lossNights` yet, so no config group exists.
- **The decline rule is deferred** (decision 5): `lossNights` counts the
  nightly losses, but no room closes for losses yet. Quiet venues and empty
  workspaces close as before.
- **Founders expand** (adjusted decision 2): a founder that already owns an
  open venue firm adds new rooms to it, so decision 6's "not run an open
  business already" and the old `RunsOwnVenue` exclusion are gone. A founder
  starts junior (`jobLevel = 0`, adjusted decision 4); decision 3's
  owner-manager rules — leaving its job at its old level, never taking
  another — are not built.
- **The start spread is one founder per venue room** (adjusted decision 3),
  replacing decision 9's chains for a third of the rooms.
- **Wind-up keeps the husk** (adjusted decision 8): the wound-up firm stays
  in `economy.organizations`, closed, its loan paid or written off and its
  credits paid out to its owners as decision 7 says.
- **Not touched**: the `BusinessNames` module (Y2 — firm names keep the forms
  `FoundVenueFirm` uses), the `Businesses.cpp` module (Y3 — the venue code
  stays in `VenueFirms.cpp`), industry founders (Y5), loss-driven closings in
  a nightly review (Y6), owner-manager job keeping (Y7), the
  inspector/statistics/chronicle pages (Y9) and the balance run (Y10).
