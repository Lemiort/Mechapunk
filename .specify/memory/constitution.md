# Mechapunk Constitution

## Core Principles

### I. Determinism Above All (NON-NEGOTIABLE)

The same `WorldState` and the same `SimSettings` MUST give the same future
on every machine. All simulation randomness comes from the saved `Pcg32`
(`state_.random`) or `Pcg32::FromSeed(seed, stream)` with a fixed stream
during generation; robots act in id order. The iteration order of an
`unordered_map`/`unordered_set` MUST never decide an outcome or a random
draw: iterate vectors, sorted maps or `state_.robots`, or sort first. A new
tunable number goes into `SimSettings`
(`sim/include/mechapunk/sim/Settings.hpp`) and its table in
`sim/src/Settings.cpp`, never into a `constexpr` in a source file.
Rationale: the headless replay, the save fixtures and every functional
claim about seeds 1-20 are only meaningful if the simulation is
reproducible on every machine.

### II. Money Adds Up (NON-NEGOTIABLE)

Credits move only through `World::Pay`, `PayOrBorrow`, `PayBill`, `Sell`,
`Lend`, `Withdraw` (all in `sim/src/Money.cpp`); money is created or
destroyed only by `World::ChangeMoney`, which logs an `Emission`.
`ValidateEconomy` checks that robots' and organizations' credits plus the
supply market equal `created - destroyed`, and every `economy:` line of
the headless runner keeps `money` equal to `in all` minus `destroyed`.
Savings are not money: `Robot::savings` is what the bank owes. In tests,
credits change only with `sim::SetCredits`. Rationale: the closed economy
is the game's central contract; a leak that compounds silently is
indistinguishable from a bug for weeks.

### III. Saves of the Current Version Load (NON-NEGOTIABLE)

Any change to `WorldState` or a type inside it is a save format change:
bump `kCurrentSaveVersion` and `kGameVersion` in
`sim/include/mechapunk/sim/Save.hpp` and replace the fixture and the tests
(`tests/fixtures/saves/vN-city.json` from `mechapunk-sim --seed 11
--robots 100 --minutes 28440 --save ...`, plus the row and sentence in
`tests/fixtures/saves/README.md`). Saves older than
`kOldestSupportedSaveVersion` are not supported, so no migration is needed;
a migration kept for a supported version is frozen once released. New
settings follow the guide's "adding a setting" recipe and
`Settings.EverySettingAtItsLimitsKeepsTheCityRunning`. Rationale: players'
cities must survive every update without data loss or silent corruption.

### IV. Robots Never Teleport; Validation Stays in Step (NON-NEGOTIABLE)

Robots walk through doors, corridors, stairs, streets and metro platforms;
`CityView::RobotPosition` and `DriverPlacement` build every path. Hiding
robots nobody can see is fine; jumping is not. The simulation decides
which room a robot is in; the view decides how it gets there.
`ValidateWorldState` (`sim/src/Validation.cpp`, plus `ValidateEconomy` and
`ValidateSocial`) runs on every load and is kept in step with new state.
Rationale: the city is observed, not computed off-screen; a robot that
appears somewhere breaks the world's promise and hides simulation bugs.

### V. Small Modules, Small Context (NON-NEGOTIABLE)

No source file exceeds 10,000 tokens and no module exceeds 25,000 tokens
(`scripts/context_budget.py`, run by ctest as `ContextBudget`; size is
(bytes - CR count) / 3.5). Every `.cpp`/`.hpp` under `sim/`, `app/`,
`tests/` and `tools/` belongs to a module in that script. A new feature
with its own data gets its own files (`Gangs.hpp`, `Gangs.cpp`,
`GangTests.cpp` pattern) instead of growing `World.hpp` or a big file.
Files are split by topic as `docs/MODULES.md` ("Splitting a file")
describes. Rationale: the project is built for models with a ~57k-token
context; a module is what one task needs open at once.

## Build, Test and Toolchain

C++23, own engine NEE (`external/NEE`, git submodule), Windows, LLVM-MinGW
clang, Conan, CMake; build tree `build/build/Release`. From the repo root:

- Build everything: `cmake --build build/build/Release`
- Quick check (unit tests):
  `ctest --test-dir build/build/Release -j 8 -LE functional`
- Whole-city claims (seeds 1-20):
  `ctest --test-dir build/build/Release -L functional`
- Module budget: `python scripts/context_budget.py`
- Quick sim run: `build/build/Release/mechapunk-sim.exe --seed 1 --robots
  2000 --days 6 --quiet`
- Long-run balance, only when a step asks for it:
  `build/build/Release/mechapunk-sim.exe --seed 1 --robots 10000 --days
  40 --quiet`

The check that runs fits the change (`docs/IMPLEMENTATION_GUIDE.md`
section 2): view and UI work needs build and ctest only; a simulation rule
adds a test of the rule and the quick run; city generation or growth adds
the functional claims; a change to the economy's balance adds the 40-day
run. A pure move of code (a split, a rename) is proven byte for byte with
`--seed 7 --robots 2000 --days 6 --all --save X.json` before and after.
Never pick a seed to make a test pass; a test never skips itself
(`GTEST_SKIP`) because it found no data.

Game work is committed straight to `master` and pushed, one commit per
step; NEE (`external/NEE`) changes only through GitHub pull requests that
the user merges. Style: clang-format/clang-tidy as configured; comments
are full, plain sentences explaining why; UI is plain Dear ImGui calls. Do
not drive or screenshot the game window unless the user says the machine
is free.

## Mandatory Workflow Gates

### Gate 1: Architecture & Docs Sync

Before planning or changing module boundaries, consult the architecture
artifacts: the Graphify knowledge graph (`graphify-out/GRAPH_REPORT.md`
for broad context, `graphify query` against `graphify-out/graph.json` for
focused questions, `graphify-out/manifest.json` for per-file freshness)
and the implementation overview (`docs/IMPLEMENTATION_GUIDE.md`,
`docs/MODULES.md`). Whenever dependencies or system contracts change,
update those artifacts in the same change: refresh `graphify-out/` with
the graphify tooling (incremental update for changed files, full rebuild
after deletions), refresh `docs/MODULES.md` with
`python scripts/context_budget.py --markdown`, and keep the guide's task
list and rules in step. A change that alters what a module owns, who
depends on it, or a public header in `sim/include/mechapunk/sim/` is not
done until the artifacts agree with the code.

### Gate 2: File Token Budget

Run `python scripts/context_budget.py` from the repository root on every
change; it covers the modified files and the modules they belong to.
Limits: no file over 10,000 tokens, no module over 25,000 tokens (size =
(bytes - CR) / 3.5). If a modified file exceeds the file budget,
decompose it into smaller modules before finishing the task, following
`docs/MODULES.md` ("Splitting a file"): group functions by topic (target
2k-6k tokens per file), move code only, add the new files to the
CMakeLists and to a module in `scripts/context_budget.py`, prove the
seed-7 replay byte for byte, and regenerate the `docs/MODULES.md` table.
Every new source file goes into a module in the script before the task is
done.

### Gate 3: End-to-End Traceability

Every requirement carries a REQ number in the requirements registry - the
index `docs/REQUIREMENTS.md` and the per-feature files under
`docs/requirements/` - the sole source of requirements: REQ-001..REQ-241
are the rules of completed work (final - never renumber, never reuse),
REQ-242..REQ-263 are open or paused steps, one REQ per unfinished step.
Each entry carries the rule's full text and its current code and test
anchors, or, for an open step, its work instructions (module, save change,
dependencies, what to do, tests, check); read one feature file or grep a
REQ id, never every file. The design decisions behind the systems are
recorded in `docs/DECISIONS.md`. Open work is dispatched from its entry;
the commit that finishes a step ticks its entry. Implementing code and
tests carry the tag in a comment: `// REQ-XXX` (C++ comment syntax),
`# REQ-XXX` in scripts. The chain runs both ways: from a requirement to
the files, code and tests that implement it, and from any changed file
back to the requirement it serves. Work with no REQ link, or code with no
REQ tag, is not complete.

The gate is retroactive: work already done is tagged too. The registry
absorbed the requirements of the completed task files in `docs/tasks/` and
of the retro-trace index (`.specify/memory/retro-trace-index.md`); both
were retired to git history on 2026-12-21 (task files: `git log --
docs/tasks/`; the full first items plan: `git show
e400599^:docs/tasks/P-items.md`). The backfill that built the tags ran
task by task - one commit per task file; code changes in a backfill step
are comments only, proven by the build and ctest. A file changed by other
work before its backfill carries its tag from that change on.

### Gate 4: Verification Gate

A task step is never marked done in the requirements registry
(`docs/requirements/`) until all four hold:

1. Build passes: `cmake --build build/build/Release`.
2. Tests pass: the checks that fit the change (Build, Test and
   Toolchain).
3. `python scripts/context_budget.py` passes (exit 0, no PROBLEM lines).
4. A read-only review by the `reviewer` agent verifies the change aligns
   with its registry entry and this constitution.

Marking a step done before all four hold is a governance violation. The
same commit that ticks the entry carries its change, per
`docs/IMPLEMENTATION_GUIDE.md` section 1.

## Governance

This constitution supersedes all other practices and agent instructions
for game work. `CLAUDE.md`, `docs/IMPLEMENTATION_GUIDE.md` and
`docs/MODULES.md` are the operational detail behind it and MUST stay
consistent with it; where they conflict, this constitution wins and the
conflict is fixed in the same change.

Agent dispatch details are operational, not governance: which agent of
the roster (planner, coder, researcher, reviewer, task-runner,
quick-fixer) runs a step, and the model and reasoning settings behind it,
live in the agent instruction files and the OpenCode agent configs, never
in this constitution.

Amendment procedure: amendments are made through the Spec Kit constitution
workflow (the scaffold resolves with
`.specify/scripts/powershell/resolve-template.ps1 constitution-template`);
each amendment records a Sync Impact Report, bumps the version and updates
the date line below. Versioning policy: semantic versioning - MAJOR for
backward-incompatible governance changes (principle removals or
redefinitions), MINOR for a new principle or section or materially
expanded guidance, PATCH for clarifications, wording and typo fixes.
Compliance review: every task completion passes the Verification Gate
above; any review of game work checks alignment with these principles,
and a discovered violation is fixed, or an explicit amendment proposed,
before more work lands on it.

Runtime guidance files: `CLAUDE.md` (quick reference),
`docs/IMPLEMENTATION_GUIDE.md` (how to work, the rules, the task list),
`docs/MODULES.md` (module map, splitting recipe), `docs/REQUIREMENTS.md`
(the requirements index), `docs/requirements/` (the per-feature requirement
files, the sole source of requirements), `docs/DECISIONS.md` (the design
decisions), `graphify-out/` (the architecture graph).

**Version**: 1.1.1 | **Ratified**: 2026-12-21 | **Last Amended**: 2026-12-22
