# Contract: the viewer program

`mechapunk-buildings.exe`, beside the game in the download. Window title "Mechapunk objects".

## Command line

| Call | Result |
| --- | --- |
| no arguments | opens with a building, as the lab does today |
| `--object "<name>"` | opens with that object; upper and lower case are the same; `group/name` settles a name that two groups have |
| `--pictures <folder>` | no visible window; one picture for each object (with REQ-294, for each of its levels), then a summary; ends by itself. Robot parts and clothes get three pictures: front, back and from below |
| anything else | prints the usage, exit code 2 |

- An unknown name, or one that two groups have: the program says so in the panel and in the log, and opens with the list. This is not an error exit.
- A path given is relative to the folder the program was called from.
- The list and `--pictures` offer the groups the viewer can draw so far; after REQ-294 that is every group.
- `--pictures`: exit code 0 when every object offered drew something and no file was missing; otherwise 1, with the names listed.

## Files

- Reads shaders, models, textures and robots from the current folder, or from its own folder when they are not there.
- Writes only its window layout and panel settings in the user's data folder, as today, and the pictures asked for. It opens no city.
- A missing file is named once in the log and does not end the program. Without the robots' files the other objects still work.

## Keys

L: next level of detail. The lab's keys stay as they are.

## Download

In the `install` and `bundle` targets, so also in the updates. No entry in the game's menus. The player's README names it in one sentence.
