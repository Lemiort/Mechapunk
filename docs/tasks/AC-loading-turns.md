# AC. The loading screen turns while the world loads on a worker thread

Status: done 2026-12-15; user to check the loading screen in the game:
launching now shows the status of each step with a spinner turning under it
while the world loads on a worker thread - reading the save, rebuilding the
city, generating a new one - then "Preparing the game ..." until the first
frame. Build and ctest (487) pass. Save version unchanged: 83.

Task AB's loading screen shows the status of each step, but the window sits
still between them: `Show` is called once as a step begins, then the slow
work - reading and rebuilding the save, generating a town - runs on the main
thread with the last frame on screen, so nothing moves while it loads. The
user asked for the startup to feel alive, with something moving, and for the
world to load in the background while the screen stays up.

## Design

- The spinner (AC1, loading-screen): a faint ring with a bright arc sweeping
  round it under the status, drawn with the ImGui draw list - no raw GL. Its
  angle follows ImGui's clock, which the overlay feeds the wall-clock deltas
  through `ImGui_ImplGlfw_NewFrame`, so it turns at a steady rate however the
  frames are paced. `Show` centres the status and the spinner as one group.
- The background load (AC2, startup): `LoadWorldOnScreen` runs
  `LoadOrCreateWorld` on a `std::jthread` while the main thread keeps the
  screen alive. The world is pure CPU and file work with no GL calls, so it
  leaves the main thread; the GL context stays where the screen is drawn. The
  worker reports each step through the status sink into a mutex-guarded slot;
  the main thread shows the latest status and turns the spinner in a loop
  paced by the swap (vsync is on) until the worker is done, then joins it and
  hands the world to the Game. The slot is declared before the thread, so the
  thread is joined - and its last writes to the slot finish - before the slot
  is destroyed, even if a frame throws on the way out.
- The renderer and the city view are GL-bound and stay on the main thread
  inside the Game, so "Preparing the game ..." is still the last frame until
  the first game frame, as in AB. Backgrounding the load keeps the window
  responsive and the screen moving; it does not shorten the wall-clock start.

### - [x] AC1. The spinner turns under the status (loading-screen) [REQ-199]
**Depends on:** nothing. **Save change:** no.
**Open:** `app/LoadingScreen.hpp`, `app/LoadingScreen.cpp`.
**Do:**
1. A `DrawSpinner` helper draws a faint full ring and a bright arc sweeping
   round it, the arc's start turning with `ImGui::GetTime`; `Show` centres
   the status and the spinner below it as one group.
2. No raw GL and no GLFW beyond the swap and poll the overlay already needs:
   the ring is the ImGui draw list and the clock is ImGui's own.
**Tests:** none - window code; the build is the check.
**Check:** build, `python scripts/context_budget.py`.

### - [x] AC2. The world loads on a worker while the screen turns (startup) [REQ-200] [REQ-201]
**Depends on:** AC1. **Save change:** no.
**Open:** `app/Startup.hpp`, `app/Startup.cpp`.
**Do:**
1. `LoadWorldOnScreen` runs `LoadOrCreateWorld` on a `std::jthread`; the
   worker reports each step into a mutex-guarded slot holding the status, the
   world, a failure and a done flag.
2. The main thread shows the latest status and turns the spinner in a loop
   paced by the swap until the worker is done, joins it, rethrows a failure
   and returns the world. The slot is declared before the thread so the
   thread is joined before the slot is destroyed.
**Tests:** none - window code.
**Check:** build, ctest; the user looks in the game.