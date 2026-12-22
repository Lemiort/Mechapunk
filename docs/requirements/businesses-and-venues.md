# Businesses and venues

Venue business life-cycles: the founder robots and firms that own venues (built in adjusted form, save v83), and the open steps that remain - business names, industry founders, the inspector and statistics pages, and balance.

REQ coverage: REQ-183..REQ-189, REQ-243..REQ-252 (REQ-244, REQ-247, REQ-251, REQ-252 open).

## Implemented rules

- REQ-183 | Save format v83: Organization gains founder, foundedAt, closedAt, profitAverage and lossNights (after payPercent, before today/yesterday). | sim/include/mechapunk/sim/Save.hpp, sim/include/mechapunk/sim/Economy.hpp, tests/SaveFixtureTests.cpp
- REQ-184 | Nightly profit: revenue minus wages, supplies, upkeep, rent and taxes, after city hall/tax and before the dividend step; profitAverage = (avg*6+profit)/7; lossNights counts losing nights; saved, never read. | sim/src/Settlement.cpp, tests/EconomyTests.cpp
- REQ-185 | Every newly opened venue room goes to a founder robot; the fallback is the debt-free venue firm with the most spare credits, else the unit stays empty; there is no 60/40 foundingPercent split. | sim/src/VenueFirms.cpp, sim/src/Founding.cpp, tests/VenueFirmsTests.cpp
- REQ-186 | A founder owning an open venue firm adds the new room to it; a new firm (junior, jobLevel 0) is founded only when the founder owns none; the RunsOwnVenue exclusion is dropped. | sim/src/VenueFirms.cpp, tests/VenueFirmsTests.cpp
- REQ-187 | One founder per venue room at the start: every affordable room of a new city gets a random robot founder; unaffordable rooms fall back to chains, else stay empty. | sim/src/Founding.cpp, tests/VenueFirmsTests.cpp
- REQ-188 | Wind-up keeps the husk: a wound-up firm stays in economy.organizations with closedAt set, owners cleared and credits paid out; it is never erased. | sim/src/VenueFirms.cpp, tests/VenueFirmsTests.cpp
- REQ-189 | IsOpen (closedAt == 0) and IsBusiness (Corporation of Venues or Industry) helpers; every organization-choice loop in the venue-firm code skips closed organizations. | sim/src/Economy.cpp, sim/src/VenueFirms.cpp
- REQ-243 | Y1 business records: landed in adjusted form as REQ-183 (the five saved fields), REQ-184 (the nightly profit) and REQ-189 (the IsOpen/IsBusiness helpers), with Economy.ProfitAverageFollowsTheBooks; the BusinessSettings group is deliberately not built - nothing reads profitAverage/lossNights yet (DECISIONS Businesses, adjusted 7). | sim/include/mechapunk/sim/Economy.hpp, sim/src/Economy.cpp, sim/src/Settlement.cpp, tests/EconomyTests.cpp
- REQ-245 | Y3 a robot founds a business: landed on the venue side - Founding.cpp's capital and eligibility pass (REQ-185, REQ-187) and FoundVenueFirm (shares = capital / kCreditsPerShare, the capital paid from credits then savings, CorporationFounded with .robot, the founder takes the room's job); the generic Businesses.cpp was never built and industry founding belongs to REQ-247. | sim/src/Founding.cpp, sim/src/VenueFirms.cpp
- REQ-246 | Y4 who opens a venue: landed in adjusted form - OpenUnit's venue branch goes through ChooseVenueOwner (REQ-185), a founder owning an open venue firm expands it (REQ-186), every organization-choice loop skips closed organizations (REQ-189); decision 4's profit-based opening and the foundingPercent draw are superseded (DECISIONS Businesses, adjusted 1 and 6). | sim/src/Units.cpp, sim/src/VenueFirms.cpp
- REQ-248 | Y6 wind-up: landed - WindUpVenueFirms (nightly, from the units review) pays or writes off the loan of a firm that runs no venue room, pays its credits out to the owners (a firm owned by nobody leaves its rest to City Hall), keeps the husk (REQ-188) and emits CorporationClosed, saved by name with chronicle, statistics and describe texts. Decision 5's loss-closing is deferred by design (adjusted 6); the BusinessFailed memory and businessesClosed counter are dropped - counts come from the saved founder/foundedAt/closedAt fields. | sim/src/VenueFirms.cpp, sim/src/Units.cpp, sim/src/Save.cpp, sim/src/Describe.cpp, app/ChronicleLists.cpp, app/StatisticsChronicle.cpp
- REQ-249 | Y7 owner-managers stay: the founder takes the room's job and runs the venue, and an owner can never be fired from it (both sites tagged // REQ-249; the firing protection deliberate since 5f5d4a8); ReviewJobs hires only the jobless and no other code reassigns an employed robot; founders start junior (adjusted 4). The RunsBusiness helper and the OwnerManagersKeepTheirJob test as originally written were never built. | sim/src/VenueFirms.cpp, sim/src/Careers.cpp
- REQ-250 | Y8 independents at the start: landed per REQ-187 - one founder per venue room at the start, unaffordable rooms falling back per REQ-185; decision 9's chains-for-a-third spread is superseded (adjusted 3); the test is VenueFirms.ANewCitySpreadsItsVenuesOverManyFirms. | sim/src/Founding.cpp, tests/VenueFirmsTests.cpp

## Open and paused steps

Y1, Y3, Y4, Y6, Y7 and Y8 landed in adjusted form (Implemented rules above); where the old plan and the adjusted build differ, the adjusted build wins, and docs/DECISIONS.md (Businesses: decisions 1-10 of 2026-12-12 and the adjusted decisions 1-9 of 2026-12-15) records which mechanics were superseded. What remains is re-read against save v83 and audited 2026-12-22: Y2, Y5, Y9 and Y10 below. Every step: build, ctest, the step's check, commit and push with the step ticked; every sim step runs the quick run (--seed 1 --robots 2000 --days 6 --quiet), and money must add up.

#### REQ-244 (Open): Y2 - Business names

- Status: Open (planned, dispatchable)
- Module(s): business-names (new module)
- Save change: no
- Depends on: nothing
- Do: new `sim/include/mechapunk/sim/BusinessNames.hpp` and `sim/src/BusinessNames.cpp`: `[[nodiscard]] std::string BusinessName(Sector sector, RoomKind kind, std::string_view founder, Pcg32& random);` - half the time, `"<founder's last word>'s <kind word>"` ("Rook's Diner"); otherwise `"<adjective> <noun> <kind word>"` from lists of at least 24 adjectives and 24 nouns, in the cyberpunk tone of the existing names. Kind words: one list per venue kind (at least 3 words each, e.g. Bar: "Bar", "Tavern", "Lounge"). Industry: "Works", "Fabrication", "Systems", "Labs", "Industries", "Assembly". Exactly two draws from `random`, so callers can count them. Apply the name to newly founded firms only - existing firms keep their names, so no save change. Add the module to `context_budget.py` and `docs/MODULES.md`.
- Tests: `BusinessNames.SameDrawsSameName`, and 200 names for one kind give at least 100 different names.
- Check: build, ctest.
- Open files: the naming sites the module unifies or sits beside - `sim/src/VenueFirms.cpp` (`FoundVenueFirm`'s "{founder}'s {label}" form) and `sim/src/Corporations.cpp` (`kNewCorporationNames`'s industry form); `sim/include/mechapunk/sim/Venues.hpp` (`VenueNames`), `sim/src/Founding.cpp`'s `ChainKind` and name lists (`rg -n "ChainKind|kChainNames" -A 12 sim/src/Founding.cpp`) for the tone, `sim/include/mechapunk/sim/Random.hpp` (`Pcg32`), `sim/CMakeLists.txt`.
- Audit note (2026-12-22): scope unchanged; `BusinessName` applies to newly founded firms only (user decision: no save migration, existing firms keep their names); the firm names keep the forms `FoundVenueFirm` and `EmployerForNewWorkplace` use today, and this module is new work.

#### REQ-247 (Open): Y5 - Who builds a workplace

- Status: Open (planned, dispatchable)
- Module(s): corporations
- Save change: no
- Depends on: nothing (Y4 landed)
- Do: in `EmployerForNewWorkplace` (sim/src/Corporations.cpp), when every industry corporation is full and a new one would be founded, let a qualifying robot found the industry business first: eligibility mirrors `ChooseVenueOwner` (sim/src/VenueFirms.cpp) - resting, debt-free, holding the capital beyond its pocket money - and the founder pays the capital into the firm and takes shares for it as `FoundVenueFirm` does (shares = capital / kCreditsPerShare), with `founder` and `foundedAt` set (REQ-183). The industry capital has no room to read off (the site has none yet) and no setting exists (REQ-243), so the step picks the value - decision 6's 2500 cr is the draft - and notes it. The old share-selling founding stays as the last fallback only when no robot can found. A founder of an industry business takes a job in the new workplace when the site finishes: until then it keeps its job; the construction finish step looks up `founder` of the owner and hires it into the first workspace room.
- Tests: `Businesses.RobotsFoundIndustry`: in a growing town (`TownSettings`, 300 days), at least one industry business has a robot founder.
- Check: build, ctest, `--town --days 300 --quiet`.
- Open files: `sim/src/Corporations.cpp` (`EmployerForNewWorkplace`, `kNewCorporationNames`), `sim/src/VenueFirms.cpp` (`ChooseVenueOwner`'s eligibility rule, `FoundVenueFirm`'s capital and shares), `sim/include/mechapunk/sim/World.hpp`.
- Audit note (2026-12-22): industry founders are new work - `EmployerForNewWorkplace` has share-sale founding only today; Y4's venue side landed (REQ-245, REQ-246), so nothing blocks this step.

#### REQ-251 (Open): Y9 - Businesses in the inspector, statistics and chronicle

- Status: Open (planned, dispatchable)
- Module(s): inspector, statistics, chronicle
- Save change: no
- Depends on: nothing (Y6 landed)
- Do: the organization page shows the founder (a link), the founded and closed dates, and "closed" for a wound-up business. The organization list can hide closed ones (on by default). Statistics shows businesses open and founded or wound up today, counted from the saved `founder`, `foundedAt` and `closedAt` fields (REQ-183) - no new counter, no save change. The chronicle and statistics texts for `CorporationFounded` and `CorporationClosed` already exist and stay as they are.
- Tests: `OrganizationListsTests` for the closed filter.
- Check: build, ctest. The user looks in the game.
- Open files: the organization page (`rg -n "DrawOrganization" app`), `app/OrganizationLists.cpp`, `app/Statistics.cpp` (the economy tab), `app/ChronicleLists.cpp` and `app/StatisticsChronicle.cpp` (the existing texts, for reference).
- Audit note (2026-12-22): the generic `CorporationFounded`/`CorporationClosed` chronicle and statistics texts already exist (app/ChronicleLists.cpp, app/StatisticsChronicle.cpp, sim/src/Describe.cpp); no founder, dates or "closed" appears in app/ today, and Y6's dropped counter means the statistics count from the saved fields.

#### REQ-252 (Open): Y10 - Balance

- Status: Open (planned, dispatchable)
- Module(s): businesses
- Save change: no
- Depends on: REQ-247, REQ-251
- Do: run `--seed 1 --robots 10000 --days 40 --quiet` and `--town --days 600 --quiet`. Write down the number of open businesses per sector on days 1, 10, 20 and 40, founded and closed in total, and the day-40 `economy:` line. Healthy means: open businesses neither run away (more than one per 3 venue rooms) nor die out; closings happen; money adds up. If not, tune only the existing venue and economy settings (one at a time, noted), never the rules.
- Tests: the runs above.
- Check: the runs above.
- Open files: the existing venue and economy settings in `sim/include/mechapunk/sim/Settings.hpp` - there is no BusinessSettings group (REQ-243, DECISIONS Businesses, adjusted 7).
- Audit note (2026-12-22): the balance run is new work; the tuning knobs are the existing venue/economy settings - the BusinessSettings group was deliberately not built.