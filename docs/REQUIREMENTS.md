# Mechapunk requirements

The living index and the SOLE source of requirements (the constitution's Gate 3: End-to-End Traceability). The numbers are FINAL - never renumber, never reuse. REQ-001..REQ-241 are the implemented rules of finished work (done, tagged in the implementing code and tests); REQ-242..REQ-296 are the open or paused steps, one REQ per unfinished step, each carrying its work instructions. Of REQ-242..REQ-276, seven (243, 245, 246, 248, 249, 250, 255) were audited against the code on 2026-12-22 and six (264 to 269) were implemented and closed on 2026-12-23, and seven (270, 271, 272, 273, 274, 275, 276) from 2026-12-24 on - all marked Implemented in their feature files; REQ-277 to REQ-284 were added on 2026-12-25 for animated robots, of which REQ-277, REQ-278, REQ-279 to REQ-284 were implemented and closed the same day; REQ-285 to REQ-291 were added on 2026-12-26 for building levels of detail, and REQ-292 the same day for clicks on robots, all implemented; REQ-293 to REQ-296 were added on 2026-12-27 for the object viewer, whose REQ-258 to REQ-261 were rewritten the same day; REQ-302 to REQ-316 were added on 2026-12-28 for the civic centre; with the other fifteen they are the open or paused steps below. The entries live in the per-feature files under `docs/requirements/`; the design decisions behind the systems live in `docs/DECISIONS.md`. Task provenance is retired to git history.

## How to read

For a small context: never dump every file. Read ONE feature file, or grep a single entry:

```
rg -n "REQ-253" docs/requirements
```

Code and tests carry bare tags (`// REQ-XXX` in C++, `# REQ-XXX` in scripts); `rg "REQ-237" sim app tests` finds a rule's sites, and its feature file gives the text and anchors. A rule text starting with `[visual]` is purely visual, UI or rendering: it is checked by eye, so the trace report expects its code tag but no test tag; a rule with logic a test could check (a pick, a count, a hash, geometry) does not get the marker. `[measured]` marks a limit on speed or coverage that a script measures on the development PC instead of ctest (`requirements/quality.md`); it needs its code tag too. A step is ticked by marking its entry done, in the commit that finishes the step.

## Features

| File | Scope | REQ coverage |
| --- | --- | --- |
| `requirements/streets-and-lots.md` | Streets, land and lots: widths, blocks, frontages, lot sizing and placement. | REQ-121..124, 163..172 |
| `requirements/buildings-and-kit.md` | Building styles, massing, floor plates, the kit, the architect in the sim, rooms from plans, venue styles. | REQ-036..043, 092..101, 109..120, 125..132, 147..154, 253, 297 |
| `requirements/construction.md` | Construction projects and sites, supplies, demolition and redevelopment, a city that grows. | REQ-026..035, 044, 045, 048..050, 055, 140..146, 226..231, 254..256 |
| `requirements/metro.md` | Guideway and track, timetables, trains, the metro authority and planner, stations, platform roofs. | REQ-051, 068..078, 155..159, 190..195, 210..212 |
| `requirements/walks-and-routes.md` | Booked routes, walks, boarding, elevators and the route view. | REQ-079..088, 160..162 |
| `requirements/economy-and-banks.md` | Money, newcomers' savings, founding, banks, the price index and the policy rate. | REQ-046, 047, 052..054 |
| `requirements/businesses-and-venues.md` | Venue business life-cycles: the founder robots and firms, and the open business steps. | REQ-183..189, 243..252 |
| `requirements/gangs-and-crime.md` | Gangs, joining, robbery, arrests, officers, gang fights, crime statistics. | REQ-007..018 |
| `requirements/robots-and-bodies.md` | Robot behaviour and needs, body parts and injuries, items, the tick rhythm. | REQ-056..067, 089..091, 102..108, 262, 263 |
| `requirements/rendering-and-weather.md` | The inside cutaway, screen-space reflections, the wet look, noir weather, sign ads. | REQ-133..139, 202..209, 213..218 |
| `requirements/ui-and-chronicle.md` | The inspector's organization pages, links and lists, and the chronicle. | REQ-001..006, 019..025, 257, 292 |
| `requirements/building-lab.md` | The object viewer: any object of the game in any of its states and levels of detail, without running a city. | REQ-258..261, 293..296 |
| `requirements/shell-and-updater.md` | Startup, loading screen, main menu, async boot, the updater and releases, data paths. | REQ-196..201, 219..225, 232..241 |
| `requirements/graphics-settings.md` | The Graphics Settings menu: stored player render settings, the settings screen and the pause menu. | REQ-264..269 |
| `requirements/simulation-speed.md` | How fast the city runs, how it is measured, and the data kept to make it fast. | REQ-270..276 |
| `requirements/animated-robots.md` | Robots drawn from body parts and clothes that are items of the city, with animation and levels of detail. | REQ-277..284 |
| `requirements/building-levels.md` | Buildings drawn at three levels of detail by their distance, with shared facade tiles. | REQ-285..291 |
| `requirements/testing-and-tooling.md` | Staged test worlds, population and functional methodology, the sanitized build. | REQ-173..182, 242 |
| `requirements/quality.md` | How good the game must be: lines the tests run, pictures a second, speed and memory of the simulation, and the scripts that check it. | REQ-298..301 |
| `requirements/civic-centre.md` | The central square, City Hall, the intercity station and its newcomers, life on the square, the metro below it. | REQ-302..316 |

## Open and paused

| REQ | Step | Status | Feature file |
| --- | --- | --- | --- |
| REQ-242 | U1 - A sanitized test build (build, tests) | Open | testing-and-tooling.md |
| REQ-244 | Y2 - Business names | Open | businesses-and-venues.md |
| REQ-247 | Y5 - Who builds a workplace | Open | businesses-and-venues.md |
| REQ-251 | Y9 - Businesses in the inspector, statistics and chronicle | Open | businesses-and-venues.md |
| REQ-252 | Y10 - Balance | Open | businesses-and-venues.md |
| REQ-253 | V1 - Halls of a venue building in one function | Open | buildings-and-kit.md |
| REQ-254 | V2 - Hall kinds stay in their halls | Open | construction.md |
| REQ-256 | V4 - Venue sites | Open | construction.md |
| REQ-257 | V5 - Venue sites in the view | Open | ui-and-chronicle.md |
| REQ-258 | W1 - The list of objects, and which are unused | Implemented | building-lab.md |
| REQ-259 | W2 - What an object draws, shared with the game | Implemented | building-lab.md |
| REQ-260 | W3 - The viewer: pick an object and look at it | Implemented | building-lab.md |
| REQ-261 | W4 - The metro's objects | Implemented | building-lab.md |
| REQ-293 | W5 - A robot put together part by part | Implemented | building-lab.md |
| REQ-295 | W6 - A robot's parts and clothes as objects of their own | Implemented | building-lab.md |
| REQ-294 | W7 - The switch for levels of detail | Implemented | building-lab.md |
| REQ-296 | W8 - The viewer in the download | Implemented | building-lab.md |
| REQ-302 | CC1 - The centre on the land | Open | civic-centre.md |
| REQ-303 | CC2 - The square drawn | Open | civic-centre.md |
| REQ-304 | CC3 - City Hall's building | Open | civic-centre.md |
| REQ-305 | CC4 - Clerks | Open | civic-centre.md |
| REQ-306 | CC5 - The clock, and City Hall's pages | Open | civic-centre.md |
| REQ-307 | CC6 - Models of the station and the train | Open | civic-centre.md |
| REQ-308 | CC7 - The station, its track and its trains | Open | civic-centre.md |
| REQ-309 | CC8 - Newcomers come by train | Open | civic-centre.md |
| REQ-310 | CC9 - The way from the train to the street | Open | civic-centre.md |
| REQ-311 | CC10 - The square as a place to go | Open | civic-centre.md |
| REQ-312 | CC11 - Performers and tips | Open | civic-centre.md |
| REQ-313 | CC12 - Life on the square drawn, and its page | Open | civic-centre.md |
| REQ-314 | CC13 - Metro track below ground | Open | civic-centre.md |
| REQ-315 | CC14 - Ramps and the underground station drawn | Open | civic-centre.md |
| REQ-316 | CC15 - Claims, limits, documents | Open | civic-centre.md |
| REQ-262 | Z7 - A robot rests its full six hours however long the way home was | Open | robots-and-bodies.md |
| REQ-263 | P - items (the plan to make a plan) | Paused | robots-and-bodies.md |
| REQ-280 | AR4 - All parts packed and in the repository, with credits | Implemented | animated-robots.md |
| REQ-281 | AR5 - Loading the parts, and the crowds that draw them | Implemented | animated-robots.md |
| REQ-282 | AR6 - The city shows them: streets, trains, floors, movement, selection | Implemented | animated-robots.md |
| REQ-283 | AR7 - Full-size pictures only for robots seen up close | Implemented | animated-robots.md |
| REQ-284 | AR8 - The box figure goes; registry, tests and release brought up to date | Implemented | animated-robots.md |
| REQ-285 | BL1 - The trial | Implemented | building-levels.md |
| REQ-292 | A click selects a robot in an open building | Implemented | ui-and-chronicle.md |
| REQ-286 | BL2 - Batches by building, and the medium level | Implemented | building-levels.md |
| REQ-287 | BL3 - The facade tiles and the tool that bakes them | Implemented | building-levels.md |
| REQ-288 | BL4 - Simple forms and the window map | Implemented | building-levels.md |
| REQ-289 | BL5 - Districts: the simple level in the game | Implemented | building-levels.md |
| REQ-290 | BL6 - The viaduct from afar | Implemented | building-levels.md |
| REQ-291 | BL7 - Pictures approved, limits measured, documents | Implemented | building-levels.md |
