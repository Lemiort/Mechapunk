# Data Model: Pause Menu and Full-Screen Settings

Nothing new is persisted. The settings file and its ranges are those of [001's data model](../001-graphics-settings-menu/data-model.md).

## Graphics settings (one per run)

| Field | Meaning |
| --- | --- |
| committed | What is in effect outside the settings screen |
| draft | What the screen shows and previews |

| Operation | Effect |
| --- | --- |
| Open | draft = committed |
| Edit | draft changes; in game, draft is applied |
| Reset | draft = shipped defaults; not stored |
| Save | draft clamped; committed = draft; stored (a failed write keeps committed) |
| Cancel | draft = committed; in game, committed is applied |

## Pause state

`screen`: Closed, Pause or Settings. `wasPaused`: the city's pause before the menu opened. `error`: the last save failure, cleared on leaving Pause.

| From | Event | To | Effect |
| --- | --- | --- | --- |
| Closed | Esc, anything selected (spec FR-009) | Closed | clear the selection: room or robot first, then the rest |
| Closed | Esc, nothing selected | Pause | remember pause, pause the city |
| Pause | Esc / Continue | Closed | restore `wasPaused` |
| Pause | Settings | Settings | Open |
| Settings | Save | Pause | Save |
| Settings | Cancel / Esc | Pause | Cancel |
| Pause | Exit, save succeeds | (leaves) | return outcome |
| Pause | Exit, save fails | Pause | set `error` |

## Game outcome

`Run()` reports: main menu, desktop, or failure. Closing the window is desktop. "Main menu" arrives with REQ-269.

## Run loop (main)

Menu -> Game -> (main menu: Menu again | desktop or failure: end). A launch with arguments starts at Game.
