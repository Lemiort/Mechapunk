# Businesses and venues

Venue business life-cycles: the founder robots and firms that own venues (built), and the open steps for businesses that are born, grow and die.

REQ coverage: REQ-183..REQ-189, REQ-243..REQ-252 (open).

## Implemented rules

- REQ-183 | Save format v83: Organization gains founder, foundedAt, closedAt, profitAverage and lossNights (after payPercent, before today/yesterday). | sim/include/mechapunk/sim/Save.hpp, sim/include/mechapunk/sim/Economy.hpp, tests/SaveFixtureTests.cpp
- REQ-184 | Nightly profit: revenue minus wages, supplies, upkeep, rent and taxes, after city hall/tax and before the dividend step; profitAverage = (avg*6+profit)/7; lossNights counts losing nights; saved, never read. | sim/src/Settlement.cpp, tests/EconomyTests.cpp
- REQ-185 | Every newly opened venue room goes to a founder robot; the fallback is the debt-free venue firm with the most spare credits, else the unit stays empty; there is no 60/40 foundingPercent split. | sim/src/VenueFirms.cpp, sim/src/Founding.cpp, tests/VenueFirmsTests.cpp
- REQ-186 | A founder owning an open venue firm adds the new room to it; a new firm (junior, jobLevel 0) is founded only when the founder owns none; the RunsOwnVenue exclusion is dropped. | sim/src/VenueFirms.cpp, tests/VenueFirmsTests.cpp
- REQ-187 | One founder per venue room at the start: every affordable room of a new city gets a random robot founder; unaffordable rooms fall back to chains, else stay empty. | sim/src/Founding.cpp, tests/VenueFirmsTests.cpp
- REQ-188 | Wind-up keeps the husk: a wound-up firm stays in economy.organizations with closedAt set, owners cleared and credits paid out; it is never erased. | sim/src/VenueFirms.cpp, tests/VenueFirmsTests.cpp
- REQ-189 | IsOpen (closedAt == 0) and IsBusiness (Corporation of Venues or Industry) helpers; every organization-choice loop in the venue-firm code skips closed organizations. | sim/src/Economy.cpp, sim/src/VenueFirms.cpp

## Open and paused steps

The venue part is built in adjusted form (REQ-183..REQ-189, save v83); where the old plan and the adjusted build differ, the adjusted build wins, and each entry's note says what landed. Decisions 1-10 (2026-12-12) and the adjusted decisions (2026-12-15): docs/DECISIONS.md (Businesses). Every step: build, ctest, the step's check, commit and push with the step ticked; every sim step runs the quick run (--seed 1 --robots 2000 --days 6 --quiet), and money must add up.

#### REQ-243 (Open): Y1 - Business records and settings

- Status: Open (planned, dispatchable)
- Module(s): saves, settlement
- Save change: yes - the file says v81, STALE: the save bump landed at v83 with the adjusted venue part (adjusted decision 9), and the records themselves are already saved.
- Depends on: task X (done).
- Do: (1) `Organization`: `EntityId founder;`, `Tick foundedAt{};`, `Tick closedAt{};` (0 = open), `std::int64_t profitAverage{};`, `std::uint32_t lossNights{};`, each with a comment. Add `[[nodiscard]] bool IsOpen(const Organization&) noexcept` (closedAt == 0) and `[[nodiscard]] bool IsBusiness(const Organization&) noexcept` (a Corporation of Venues or Industry). (2) Settings: a `BusinessSettings business` group with `foundingPercent{60}` (0-100), `venueCapital{600}` (50-100000), `industryCapital{2500}` (100-1000000), `closeAfterLossNights{30}` (1-365). Add them wherever the other groups' ranges are validated and listed. Follow `EconomySettings`'s pattern. (3) `SettleEconomy`, after the employers' pay step: for each business, profit = today's revenue - (wages + supplies + upkeep + rent + taxes). Update `profitAverage` and `lossNights` per decisions 4 and 5. Nothing reads them yet. (4) Save v81, oldest v81, game version 0.81.0, new fixture (guide, rule 3).
- Tests: `Economy.ProfitAverageFollowsTheBooks`: one settlement with a known revenue and wages gives the expected average and loss count.
- Check: build, ctest, the quick run.
- Open files: `sim/include/mechapunk/sim/Economy.hpp` (`struct Organization`), `sim/include/mechapunk/sim/Settings.hpp` (`struct EconomySettings` and the settings root: `rg -n "struct .*Settings|EconomySettings economy" sim/include/mechapunk/sim/Settings.hpp`), `sim/src/Settlement.cpp` (`SettleEconomy`), `Save.hpp`.
- Y-adjusted note (do not redo landed work): MOST of Y1 has landed - the Organization's five fields and the IsOpen/IsBusiness helpers (REQ-183, REQ-189) and the nightly profit in SettleEconomy (REQ-184) are built at save v83, and Economy.ProfitAverageFollowsTheBooks has landed. NOT built: the BusinessSettings group (adjusted decision 7 - nothing reads profitAverage/lossNights yet, so no config group exists). Y1 shrinks to the settings group, and even that the re-plan may defer to the step that first reads the fields.

#### REQ-244 (Open): Y2 - Business names

- Status: Open (planned, dispatchable)
- Module(s): business-names (new module)
- Save change: no
- Depends on: nothing
- Do: new `sim/include/mechapunk/sim/BusinessNames.hpp` and `sim/src/BusinessNames.cpp`: `[[nodiscard]] std::string BusinessName(Sector sector, RoomKind kind, std::string_view founder, Pcg32& random);` - half the time, `"<founder's last word>'s <kind word>"` ("Rook's Diner"); otherwise `"<adjective> <noun> <kind word>"` from lists of at least 24 adjectives and 24 nouns, in the cyberpunk tone of the existing names. Kind words: one list per venue kind (at least 3 words each, e.g. Bar: "Bar", "Tavern", "Lounge"). Industry: "Works", "Fabrication", "Systems", "Labs", "Industries", "Assembly". Exactly two draws from `random`, so callers can count them. Add the module to `context_budget.py` and `docs/MODULES.md`.
- Tests: `BusinessNames.SameDrawsSameName`, and 200 names for one kind give at least 100 different names.
- Check: build, ctest.
- Open files: `sim/include/mechapunk/sim/Venues.hpp` (`VenueNames`), `sim/src/Founding.cpp`'s `ChainKind` and name lists (`rg -n "ChainKind|kChainNames" -A 12 sim/src/Founding.cpp`) for the tone, `sim/include/mechapunk/sim/Random.hpp` (`Pcg32`), `sim/CMakeLists.txt`.
- Y-adjusted note: NOT touched - firm names keep the forms `FoundVenueFirm` uses; this module is new work.

#### REQ-245 (Open): Y3 - A robot founds a business

- Status: Open (planned, dispatchable)
- Module(s): businesses (new module)
- Save change: no
- Depends on: Y1, Y2
- Do: new `sim/src/Businesses.cpp` (and a `businesses` module), `World` members declared in World.hpp: (1) `std::int64_t CapitalFor(Sector sector) const`: decision 6's capital. (2) `Robot* FounderFor(Sector sector)`: decision 6's candidate, or null. (3) `EntityId FoundBusiness(Robot& founder, Sector sector, RoomKind kind)`: allocate the organization (Corporation, sector, `founder`, `foundedAt` = now, `bank` = the founder's bank, name = `BusinessName(..., state_.random)`); the founder pays the capital: credits first, then `Withdraw` from its savings down to half `comfortableSavings`, then `Lend` to the founder for the rest; it gets shares = capital / 10; `IndexEconomy()`; emit `EventKind::CorporationFounded` with `.robot = founder.id`. The job is not set here (Y4 does that once the room exists).
- Tests: `Businesses.AFounderPaysForItsBusiness`: a robot with enough credits founds one; its credits drop by the capital, the business holds it and has one owner. Money adds up (the economy's money invariant).
- Check: build, ctest, the quick run (nothing calls it yet; same output as before).
- Open files: `sim/include/mechapunk/sim/World.hpp` (`rg -n "SellShares|Lend|MayBorrow|Withdraw|IndexEconomy|EmployerForNewWorkplace" sim/include/mechapunk/sim/World.hpp`), `sim/src/Corporations.cpp` (a model of founding), `sim/src/Money.cpp` (`Lend`, `MayBorrow`, `Withdraw`, `Pay`), `BusinessNames.hpp`, `sim/CMakeLists.txt`.
- Y-adjusted note: NOT touched - the venue code stays in `VenueFirms.cpp`. Read decision 6 against the adjusted capital rule: a founder qualifies by resting, being debt-free and holding the capital beyond its pocket money, and the capital is the room's own (`CapitalFor`), not a flat `venueCapital`.

#### REQ-246 (Open): Y4 - Who opens a venue

- Status: Open (planned, dispatchable)
- Module(s): units, businesses
- Save change: no
- Depends on: Y3
- Do: (1) `EntityId World::OwnerForNewUnit(RoomKind kind)` in Businesses.cpp: decision 4 for `Sector::Venues`, with one `state_.random.UniformInt(1, 100)` draw for the founding chance. It founds the business when a founder wins. It returns the owner, plus the founder (or none) through an out parameter. (2) `OpenUnit` uses it for venue kinds, in place of "the chain with most venues". When a founder won, after the room is set up: the founder takes the room as its job (`workspace`, `commuteAt` planned as a hire does, keeping its `jobLevel`); it leaves its old job first, as `CloseUnit` lays a robot off (without the LostJob memory). (3) Every choice of an owner skips closed organizations (`IsOpen`).
- Tests: `Businesses.NewVenuesGoToManyOwners`: a 2000 robot city run 20 days has more venue businesses than at the start, and at least one founded by a robot who now works in it. Money adds up.
- Check: build, ctest, the quick run; note how many businesses were founded in 6 days.
- Open files: `sim/src/Units.cpp` (`OpenUnit`), `sim/src/Businesses.cpp`, `World.hpp` (its declarations), `sim/src/Careers.cpp` (`rg -n "workspace =|jobLevel" sim/src/Careers.cpp`: how a robot is hired).
- Y-adjusted note (do not redo landed work): the venue side HAS landed in adjusted form - every newly opened venue room goes to a founder robot (REQ-185), founders expand (REQ-186), every organization-choice loop skips closed organizations (REQ-189). NOT built: decision 4's profit-based opening, decision 6's eligibility list and the `foundingPercent` draw (adjusted decision 1). What remains of Y4 is reconciling decision 4's `OwnerForNewUnit` mechanics with the built venue path (`sim/src/VenueFirms.cpp`); do not redo the landed founder flow.

#### REQ-247 (Open): Y5 - Who builds a workplace

- Status: Open (planned, dispatchable)
- Module(s): corporations
- Save change: no
- Depends on: Y4
- Do: `EmployerForNewWorkplace`: when `workplacesPerCorporation` is 0 or every industry business is full, it calls decision 4 for `Sector::Industry` (through `OwnerForNewUnit`'s sector logic: split it into `OwnerFor(Sector, RoomKind)`). The old share-selling founding stays as the last fallback only when no robot can found and no business qualifies. A founder of an industry business takes a job in the new workplace when the site finishes. Until then it keeps its job: store nothing new; the construction finish step looks up `founder` of the owner and hires it into the first workspace room.
- Tests: `Businesses.RobotsFoundIndustry`: in a growing town (`TownSettings`, 300 days), at least one industry business has a robot founder.
- Check: build, ctest, `--town --days 300 --quiet`.
- Open files: `sim/src/Corporations.cpp`, `sim/src/Businesses.cpp`, `World.hpp`.
- Y-adjusted note: NOT touched - industry founders are new work.

#### REQ-248 (Open): Y6 - Losing businesses close and are wound up

- Status: Open (planned, dispatchable)
- Module(s): businesses, settlement
- Save change: no
- Depends on: Y4
- Do: (1) `void World::ReviewBusinesses()`, called nightly right after `SettleEconomy`: decision 5's closing of the worst room; decision 7's winding up, using `IsUnderConstruction` for the building rule. (2) Emit a new `EventKind::BusinessClosed` (`.account` = the business, `.robot` = its founder) and count `state_.today.businessesClosed` (a new daily counter, next to `venuesClosed`). A founder who is alive remembers it (`MemoryKind::BusinessFailed`, new). (3) If the event or memory enums are saved by name, add their names where the others are listed.
- Tests: `Businesses.AnEmptyBusinessIsWoundUp`: a business whose only room is closed is wound up the next night; its loan is written off, its credits go to its owners, money adds up. `Businesses.LossesCloseTheWorstRoom`.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Businesses.cpp`, `sim/src/Settlement.cpp`, `sim/src/Property.cpp` (`Bequeath`'s write-off), `sim/src/Units.cpp` (`CloseUnit`), `World.hpp`.
- Y-adjusted note (do not redo landed work): the husk mechanism HAS landed - wind-up keeps the husk (REQ-188: a wound-up firm stays in economy.organizations, closedAt set, owners cleared, credits paid out). NOT built: `ReviewBusinesses` (decision 5's closing of the worst room and decision 7's winding up in a nightly review), `EventKind::BusinessClosed`, the `businessesClosed` counter and `MemoryKind::BusinessFailed`; the decline rule is deferred (lossNights counts, but no room closes for losses yet).

#### REQ-249 (Open): Y7 - Owner-managers stay

- Status: Open (planned, dispatchable)
- Module(s): careers
- Save change: no
- Depends on: Y4
- Do: a robot who is `founder` of an open business and works in a room that business owns is never moved to another job by `ReviewJobs`. Give `World` a `RunsBusiness(const Robot&)` helper, using an index built in `IndexEconomy`.
- Tests: `Businesses.OwnerManagersKeepTheirJob` over 20 days.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Careers.cpp` (`ReviewJobs`, `OpeningsFor`), `Economy.hpp`.
- Y-adjusted note: NOT touched - decision 3's owner-manager rules (leaving its job at its old level, never taking another while the business is open) are not built; founders start junior (`jobLevel = 0`, adjusted decision 4).

#### REQ-250 (Open): Y8 - Independents at the start

- Status: Open - SUPERSEDED IN PART: do not dispatch as written (see the note below)
- Module(s): founding
- Save change: no
- Depends on: Y4
- Do (as the file wrote it): decision 9. The chains take every third venue room of a kind (index % 3 == 0). Each other room gets `FounderFor(Venues)`, then `FoundBusiness` and the owner-manager job as in Y4, after the robots have their starting money. When nobody can afford it, the room goes to the chains as now.
- Tests: `Businesses.ACityStartsWithManyVenueOwners`: seed 1, 2000 robots, at least 20 venue businesses at the start. Re-pick seeds of seed-dependent tests by sweep.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Founding.cpp` (`rg -n "Venues: up to three chains" -A 30 sim/src/Founding.cpp`), `sim/src/Businesses.cpp`.
- Y-adjusted note (do not redo landed work): decision 9's start spread HAS BEEN REPLACED - adjusted decision 3 (REQ-187): one founder per venue room at the start; every affordable room of a new city gets a random robot founder; unaffordable rooms fall back to the debt-free firm with the most spare credits, else stay empty. Decision 9's chains-for-a-third spread is NOT to be built as written; the landed start spread must not be redone. What remains of Y8: at most re-checking the start spread and its test (`Businesses.ACityStartsWithManyVenueOwners`, or the reworked VenueFirmsTests start check) against the re-plan.

#### REQ-251 (Open): Y9 - Businesses in the inspector, statistics and chronicle

- Status: Open (planned, dispatchable)
- Module(s): inspector, statistics, chronicle
- Save change: no
- Depends on: Y6
- Do: the organization page shows the founder (a link), founded and closed dates, and "closed" for a wound-up business. The organization list can hide closed ones (on by default). Statistics shows businesses open and founded or closed today. The chronicle has texts for founding by a robot and for `BusinessClosed`.
- Tests: `OrganizationListsTests` for the closed filter.
- Check: build, ctest. The user looks in the game.
- Open files: the organization page (`rg -n "DrawOrganization" app`), `app/OrganizationLists.cpp`, `app/Statistics.cpp` (the economy tab), `app/ChronicleLists.cpp` (event texts).
- Y-adjusted note: NOT touched - the inspector/statistics/chronicle pages are new work.

#### REQ-252 (Open): Y10 - Balance

- Status: Open (planned, dispatchable)
- Module(s): businesses
- Save change: no
- Depends on: Y5-Y8
- Do: run `--seed 1 --robots 10000 --days 40 --quiet` and `--town --days 600 --quiet`. Write down the number of open businesses per sector on days 1, 10, 20 and 40, founded and closed in total, and the day-40 `economy:` line. Healthy means: open businesses neither run away (more than one per 3 venue rooms) nor die out; closings happen; money adds up. If not, tune only the four `business` settings (one at a time, noted), never the rules.
- Tests: the runs above.
- Check: the runs above.
- Open files: the four `business` settings (if the re-plan adds the BusinessSettings group; see REQ-243's Y-adjusted note).
- Y-adjusted note: NOT touched - the balance run is new work.
