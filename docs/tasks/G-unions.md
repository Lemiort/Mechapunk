# Task G: unions

Status: optional, not planned in detail: the steps below are an outline.
Before dispatching, cut them into the step form of task P (Module, Depends
on, Save change, Open, Do, Tests, Check). Each saved change takes the next
save version without a migration (guide rule 3). Anchors checked
2026-12-06: the pay step is the `payPercent` change in `SettleEconomy`
(`sim/src/Settlement.cpp`, about lines 221 to 225); `ScheduleNextCommute` is
in `sim/src/Behaviour.cpp`.

## Steps (money, careers)

- [ ] G1. State: `Union { EntityId employer; std::uint32_t members; bool
  striking; std::uint32_t lowPayNights; }` in `WorldState`, save change.
- [ ] G2. Workers of one employer form a union when its pay percent stays
  under 90% for 7 nights (`SettleEconomy`'s pay step in `Settlement.cpp`).
- [ ] G3. If pay is cut again, the union strikes for a day: its members do
  not commute (`ScheduleNextCommute` in `Behaviour.cpp`); the employer
  earns nothing that day and then raises pay. Statistics and inspector
  lines.
- [ ] G4. Union details (inspector, statistics). Follow the guide's
  section 9 (detail pages): a union page with its employer
  (`OrganizationLink`), members (clipped table: name, job room, level,
  pay), the employer's pay percent over the last 30 days (a plot from
  `DailyStats` or the union's own history), strikes so far and whether it
  strikes now. Links back: the organization page shows its union, a
  member's robot page shows "Union: <UnionLink>". Plain, tested list
  functions in `app/UnionLists.*`.
