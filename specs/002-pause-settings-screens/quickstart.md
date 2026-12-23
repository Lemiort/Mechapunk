# Quickstart: validating the pause menu and settings screens

## Every step (agent)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE functional
python scripts/context_budget.py
```

All pass; no save version change (`git diff sim/` is empty).

## In game (user; agents do not drive the window)

1. **Settings at the main menu** (REQ-267): change a value, Cancel, reopen: old value. Change, Save, restart: new value. Reset then Cancel: unchanged. Ctrl+click a slider and type 99999: it clamps.
2. **Pause menu** (REQ-268): Esc pauses and hides panels. Space, WASD, wheel and clicks do nothing. Esc resumes; if the city was paused before, it stays paused. With a robot selected, the first Esc only deselects; the same with only an organization or gang open in the inspector.
3. **Live preview** (REQ-268): Esc, Settings, drag the reflection reach and change the shadow resolution; the city follows. Cancel restores the look; Save keeps it. Press Esc while dragging a slider: it cancels.
4. **Leaving** (REQ-269): Exit to main menu, Continue - repeat ten times: the tenth visit's frame rate and loading time are within 10% of the first's, and memory in Task Manager does not keep climbing. Then New Game, Exit to main menu, Continue: the same new city. If an update is offered, quit during its download: the game closes promptly.
5. **Failed save** (REQ-268): make `%LOCALAPPDATA%\Mechapunk\mechapunk-save.json` read-only, choose an exit: the game stays in the pause menu with the error. Remove read-only; the exit works.
6. **Window close** while editing: the next launch shows the old values and the city as left.
