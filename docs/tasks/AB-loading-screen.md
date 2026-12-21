# AB. A loading screen while the city starts

Status: done 2026-12-15; user to check the loading screen in the game:
launching now shows a black window with the status of each step while the
world loads - reading the save, rebuilding the city, generating a new one -
then "Preparing the game ..." until the first frame. Build and ctest (487)
pass. Save version unchanged: 83.

Starting the game takes some seconds with a bare window and no sign of
life: the world loads from its save (measured 2026-12-15: about 1 s to read
the play save and rebuild it; a generated town takes about 0.25 s), then
the renderer compiles its shaders and the city view builds its meshes. The
user asked for a lightweight loading screen: a black window with a status
line that says what is loading now - nothing fancier.

## Design

- A new module `loading-screen` (`app/LoadingScreen.hpp/.cpp`): one black
  ImGui window over the whole viewport, the status centred in it, a little
  larger than the UI's. `Show(status)` clears to black, draws the status,
  swaps and polls the window's events; between calls the window keeps the
  last frame.
- It is a second ImGuiOverlay, and ImGui allows one context per thread
  (`ImGuiOverlay.cpp` throws when a second overlay exists): the loading
  screen is created before the world loads and destroyed before the Game's
  constructor makes its own overlay. The window keeps the loading screen's
  last frame - "Preparing the game ..." - until the first game frame.
- `LoadOrCreateWorld` (app/Startup) takes an optional status sink and calls
  it as each slow step begins: reading the save, rebuilding the city from
  it, or generating a new one.
- `LoadWorldOnScreen` (app/Startup) wraps the world load in the loading
  screen; `RunGame` (app/main.cpp) starts the game on it. The wiring lives
  in Startup because app/main.cpp is at its file budget.

### - [x] AB1. The loading-screen module (loading-screen) [REQ-196]
**Depends on:** nothing. **Save change:** no.
**Open:** new `app/LoadingScreen.hpp`, `app/LoadingScreen.cpp`; root
`CMakeLists.txt`; `scripts/context_budget.py`; `docs/MODULES.md`.
**Do:**
1. The class: the constructor takes the GLFWwindow and makes the overlay
   (no ini file - nothing is kept on disk); `Show(std::string_view status)`
   draws one frame of the black screen with the status.
2. Add the two sources to the `mechapunk` executable and the module to
   `scripts/context_budget.py`; regenerate `docs/MODULES.md`.
**Tests:** none - window code; the build is the check.
**Check:** build, `python scripts/context_budget.py`.

### - [x] AB2. The game starts on its loading screen (startup, ui) [REQ-197] [REQ-198]
**Depends on:** AB1. **Save change:** no.
**Open:** `app/Startup.hpp`, `app/Startup.cpp`, `app/main.cpp`,
`docs/IMPLEMENTATION_GUIDE.md` (section 8's table row, set to done).
**Do:**
1. `LoadOrCreateWorld` takes `const StatusSink& status = {}` - a function
   of the status text - and calls it before reading the save, before
   rebuilding the city from it and before generating a new one.
2. `LoadWorldOnScreen` (app/Startup) shows the screen: "Starting ...", each
   status of the world load, then "Preparing the game ..." for the renderer
   and the city view; the screen is destroyed before the Game is constructed
   (one overlay at a time). `RunGame` starts the game on it.
**Tests:** none - window code.
**Check:** build, ctest; the user looks in the game.