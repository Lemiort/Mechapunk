# Task F: see-through windows

Status: optional, and waiting for the game's exteriors from the building
lab's pieces (task R, "After R"): windows are drawn by those once they
land, so do F after them. The user wants more detail, never less.

## Steps

- [ ] F1 (view-massing). Lit windows by real occupancy: a window glows when its
  apartment's residents are home and awake (`EconomyFrame::owners` and
  `RobotFrame::apartment`, `activity`). Today it is a fixed pattern
  (`rg -n -i window app/CityMassing.cpp app/Massing.cpp app/CityLights.cpp`).
- [ ] F2 (floor-shell, then view-interiors). Window panes of the open building
  are glass (`SubmitTransparentMesh`, as `CityInteriors.cpp` already uses for
  glass props), so its interior shows through. The open floor's window panes
  are made in `app/InteriorShell.cpp`.
- [ ] F3. Later: a cube map or a simple room box behind lit windows of
  closed buildings.

No details step: windows add nothing new to inspect. Clicking a lit window
of a closed building could open that apartment in the inspector later.
