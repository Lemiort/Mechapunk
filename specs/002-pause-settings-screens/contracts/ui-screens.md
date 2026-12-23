# UI Contract: menu screens

Transitions are in [data-model.md](../data-model.md).

## Main menu

Buttons: Continue, New Game, Settings, Quit. "Settings" replaces "Graphics" and the buttons give way to the settings screen; the title and update controls hide with them.

## Pause menu

Centred column, no background: Continue, Settings, Exit to main menu (REQ-269), Exit to desktop. A save failure shows as a line under the buttons. City panels, statistics and the inspector are not drawn.

## Settings screen

- Heading "Settings", then feature 001's four sections with the same controls, ranges and explanatory line ([001 contract](../../001-graphics-settings-menu/contracts/graphics-settings-menu.md), which stays valid for the controls only).
- Footer: Save, Cancel, Reset to defaults.
- Every slider clamps typed values.
- In game: left column, translucent (alpha 0.6), scrolls when the window is short. Main menu: centred over the splash.
- Not stored in the ImGui ini; placed anew each frame.

## Keys while a menu is open

| Key / input | Effect |
| --- | --- |
| Esc | Pause: close. Settings: Cancel. |
| F12 | screenshot |
| Space, N, 1-8, F, T, Q, E, F5, WASD, arrows, mouse drag, click, wheel | none |

## Help text

The City panel's Controls list drops the F2 line; the Esc line reads "Esc: close the selection, then the pause menu".
