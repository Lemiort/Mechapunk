# Mechapunk

A cyberpunk robot city simulation (C++23, own engine NEE). Read
`docs/IMPLEMENTATION_GUIDE.md` first: how to work with a small context,
build and test commands, the rules that must never break (determinism,
money adds up, saves of the current version, no teleporting robots) and the task list.
Requirements live in the registry: the index `docs/REQUIREMENTS.md` and the
per-feature files under `docs/requirements/` - the sole source of
requirements; read one feature file or grep a REQ id, never every file.
Design decisions live in `docs/DECISIONS.md`. The task files are retired to
git history. `ROADMAP.md` has the milestones and known gaps.

The code is split into modules that each fit a small model's context: see
`docs/MODULES.md` for which files to open for a task, and open only those.

Quick reference:
- Build: `cmake --build build/build/Release`; test: `ctest --test-dir build/build/Release -j 8 -LE "functional|gl"`.
  A change to the start of a game adds `-L gl` (a hidden window; needs a graphics card).
  Claims about whole generated cities (seeds 1-20) run with `-L functional`:
  for changes to generation or growth; some fail today as known gaps.
- Checks fit the change (guide, section 2): view and UI work needs build and
  ctest only; a simulation rule adds the quick run
  `build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet`;
  the 40 day run at 10000 robots only when a step asks about long-run balance.
- Quality limits (test coverage, fps, simulation speed, memory;
  `docs/requirements/quality.md`): `python scripts/coverage.py` and
  `python scripts/speed_check.py`, by hand on the development PC.
- Any change to saved state: bump the save version and replace the fixture
  and tests; saves older than `kOldestSupportedSaveVersion` are not
  supported, so no migration is needed (guide, rule 3).
- Commit game work to `master` and push; NEE only through pull requests.
- Do not drive or screenshot the game window unless the user says the
  machine is free.
- Keep modules small: `python scripts/context_budget.py` (also in ctest) must
  pass; split files by topic as `docs/MODULES.md` describes.
- Dispatch work to the OpenCode agent roster by name - planner, coder,
  researcher, reviewer, task-runner, quick-fixer. Model and reasoning
  settings are pinned in the agent configs, not in instruction files:
  OpenCode leaves the reasoning effort unset when none is given and the
  provider's default applies, so pin it explicitly there - the user's
  standing choice is medium unless they say otherwise.

<!-- SPECKIT START -->
For additional context about technologies to be used, project structure,
shell commands, and other important information, read the current plan
at specs/018-stairs-and-lift-animation/plan.md
<!-- SPECKIT END -->
