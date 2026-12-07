# Task P: items (paused; to be planned again)

Status: **paused 2026-12-07, no steps to dispatch.** The full first plan,
with steps P0-P13, is in git history:
`git show e400599^:docs/tasks/P-items.md`.

## What exists (P0-P2c, done)
- `sim/include/mechapunk/sim/Items.hpp`, `sim/src/Items.cpp` (module
  `items`): an item's kind, material, quality and place; the `items`
  settings group; items are saved with the city.
- `StockCity` stocks every new city (the v68 fixture holds about 550), and
  arriving robots bring theirs (`sim/src/LifeCycle.cpp`).
- Nothing reads them yet: they are created, saved and loaded, nothing more.
  Leave them in place; do not delete them as dead code.

## Decision (the user, 2026-12-07)
Keep the items. Do not finish the old steps P3-P13 as they stand. Items
belong to a much later, larger plan: **how items are produced and
distributed** (factories and workshops making them, transport, stores'
stock, robots buying, using, wearing out and throwing them away). Robots'
belongings may also become selectable then.

## What to do later (a plan to make a plan)
When the city's buildings and rooms have settled (after task S, at least
S7), write a new task file for production and distribution:
1. Re-read the old plan from git history and keep what still fits
   (validation on load, what a robot holds, venues using stock, tools,
   batteries, weapons, item props, pages).
2. Check it against what S4-S7 changed: rooms now come from the
   architect's units, buildings have lots, buildings can be demolished
   (items in a demolished building must go somewhere).
3. Design where items come from and how they move, with the user, before
   cutting steps.
