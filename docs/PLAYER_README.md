# Mechapunk

A cyberpunk city of robots that live, work and spend their evenings on their
own. You don't control them: you watch, follow and look inside their lives.

## Starting

Double-click **mechapunk.exe**. Keep the whole folder together; the game
reads its shaders, models and textures from it.

- Needs Windows 10 or 11 (64-bit) and a graphics driver with **OpenGL 4.6**.
- The first start makes a new city. After that the game continues your city
  from `%LOCALAPPDATA%\Mechapunk\mechapunk-save.json` - the save lives
  outside this folder, so updating the game never puts your city at risk. It
  saves when you quit, and F5 saves at any time.
- Delete that save file to start over, or see the options below.

To look at the game's buildings, furniture, street and metro things and robots
one at a time, without a city, double-click **mechapunk-buildings.exe** in the
same folder.

## The menu

Starting the game without options shows the menu:

- **Continue** enters your city; it is greyed out when no city exists yet.
- **New Game** starts a fresh city. When a city exists it asks first: the
  old city is overwritten the next time the game saves, not at the click.
- **Settings** opens the graphics settings. **Save** keeps your changes for
  the city you start next, **Cancel** or Esc drops them, and **Reset to
  defaults** brings the original values back once you save.
- **Quit** closes the game.

The version stands in the bottom-right corner. Starting with any option
(see below) skips the menu; the pause menu still leads to it.

## Updating

When a newer version stands, the menu offers an **Update to ...** button.
Clicking it downloads the update, checks it against its hash and stages it
under `%LOCALAPPDATA%\Mechapunk\update`. Updating is optional - Continue
and New Game ignore it, and the download goes on while you play; closing
the game before it is done drops it. The staged update applies when the game closes:
a small updater (`mechapunk-update.exe`) mirrors the update over this
folder while the game exits, and the next start is the new version.

## Controls

| Input                          | Action                                          |
| ------------------------------ | ----------------------------------------------- |
| Click                          | Open a building; pick a room or a robot inside  |
| Double-click a robot or its name | Move the camera to the robot                  |
| F                              | Follow the selected robot                       |
| Q / E (or PgDn / PgUp)         | Floor down / up in an open building             |
| Drag (either mouse button)     | Orbit the camera                                |
| Mouse wheel                    | Zoom                                            |
| W A S D / arrow keys           | Move the camera                                 |
| Space                          | Pause or resume                                 |
| N                              | Step one minute while paused (hold to repeat)   |
| 1 to 5                         | Game speed, from slowest to fastest             |
| J                              | Skip to the selected robot's next event, or stop |
| T                              | Statistics window                               |
| F5                             | Save now                                        |
| F12                            | Screenshot, saved in `screenshots/`             |
| Esc                            | Close the selection; with none, the pause menu  |

The **City** window shows the time, speed and how many robots are resting,
working or out.

**Esc** pauses the city and opens the pause menu:

- **Continue** (or Esc again) goes back to the city.
- **Settings** changes the look - screen-space reflections, shadows, bloom
  and tone mapping - and shows it on the city as you change it. **Save**
  keeps it in `render-settings.json` in your user data folder; **Cancel**
  or Esc brings the earlier look back.
- **Exit to main menu** saves your city and goes back to the menu.
- **Exit to desktop** saves your city and closes the game.

If the city cannot be saved, the pause menu says why and stays open.

Closing the window saves the city too. Window positions are kept in `mechapunk-ui.ini` in
your user data folder (`%LOCALAPPDATA%\Mechapunk`), beside the save.

## Options

Start the game from a command prompt in this folder to use them:

```
mechapunk.exe --new                 start a new city, ignoring the save
mechapunk.exe --town                start a small town that grows over time
mechapunk.exe --seed 42             a new city from a chosen seed
mechapunk.exe --robots 2000         a new city with that many robots
mechapunk.exe --save other.json     use another save file
mechapunk.exe --follow 17           follow robot 17 from the start
```

The default city has 10000 robots. With fewer robots the game runs lighter on
slower machines.

## Problems

- **Window does not open or closes at once:** update your graphics driver;
  OpenGL 4.6 is required.
- **A save cannot be read:** the game renames it to `mechapunk-save.json.broken`
  in the same folder and starts a new city, so nothing is overwritten.
- **Saves from older game versions** are not supported; start a new city after
  updating.

`mechapunk-sim.exe` is a command-line runner that simulates a city without
graphics; most players can ignore it.

## Credits

The robots' movements come from the Universal Animation Library and the
Universal Animation Library 2 by [Quaternius](https://quaternius.com), both
CC0 1.0 (public domain). Details are in `robots/CREDITS.md`.
