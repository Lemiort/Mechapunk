# Feature Specification: Graphics Settings Menu

**Feature Branch**: `001-graphics-settings-menu`

**Created**: 2026-12-23

**Status**: Implemented; superseded in part by [002](../002-pause-settings-screens/spec.md) (2026-12-23): FR-001, FR-002, FR-010 and the storing of every change as it is made; FR-004 and FR-013 in that a change becomes permanent on Save.

**Input**: User description: "Add a Graphics Settings menu accessible from both the Main Menu and the in-game pause/City menu, persisted in UI settings without touching WorldState."

## Clarifications

### Session 2026-12-23

- Q: Which reflection controls should the graphics menu expose to the player beyond the on/off switch? → A: Reach + quality: the reflection group also exposes the step setting and the step count (within the engine's limit) so players can trade reflection quality against speed; thickness and roughness limits stay hidden at their tuned defaults.
- Q: At very high window resolutions, should reflections automatically keep covering the same share of the screen, or is raising the step setting the player's job? → A: No auto-adaptation: the player raises the step setting (or step count) via the menu; the menu explains the trade-off.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Adjust graphics while the city runs (Priority: P1)

A player watching their city opens the Graphics Settings from the in-game City (pause) menu and adjusts how the city looks - how far reflections reach, shadow quality, glow, exposure. The change shows in the running city at once: they can watch a wet street gain its mirror while they drag the reflection reach, then close the menu and carry on observing.

**Why this priority**: This is the heart of the feature - the player's first way to make the city look the way they want (readable streets, showy reflections, a noir rain) without restarting or editing files, and the slice that delivers value on its own.

**Independent Test**: Start a city, open the graphics settings from the City menu, change one setting in each exposed group, and watch the rendered city respond. No restart, no reload.

**Acceptance Scenarios**:

1. **Given** a running city, **When** the player changes a graphics setting from the City menu, **Then** the rendered city reflects the change within one second, without reloading the city or restarting the game.
2. **Given** the graphics menu open while the city runs, **When** the player pauses, steps or changes speed, **Then** the graphics settings stay adjustable and the city keeps running per its pause state.
3. **Given** a changed setting, **When** the player keeps playing (moves the camera, watches rain fall), **Then** the setting keeps applying to every later frame.

---

### User Story 2 - Graphics preferences survive a restart (Priority: P1)

A player tunes the look once; the next time they launch the game - continuing their city or starting a new one - the same look is already in place. Nothing to re-tune, nothing to remember.

**Why this priority**: Persistence is half of the feature's promise ("persisted in UI settings"); a menu whose changes vanish at restart would be re-done every session.

**Independent Test**: Change settings, quit the game normally, launch it again, and verify every changed setting is still in effect from the first frame.

**Acceptance Scenarios**:

1. **Given** changed graphics settings, **When** the player quits the game normally, **Then** the changes are stored in the player's settings.
2. **Given** stored graphics settings, **When** the game is launched again and a city (continued or new) is entered, **Then** every changed setting is in effect from the first rendered frame.
3. **Given** no settings file yet (first launch on a machine), **When** the game starts, **Then** the city is drawn with the game's default graphics.

---

### User Story 3 - Graphics settings from the Main Menu (Priority: P2)

Before any city is loaded, a player at the Main Menu opens the graphics settings, tunes reflections and shadows to taste, and only then chooses Continue or New Game - the city appears already looking the way they want.

**Why this priority**: The Main Menu exists before any world, and tuning before the first view avoids a first-run jolt; it reuses the same menu and the same stored settings, so it is a natural second entry point rather than core value.

**Independent Test**: Launch the game bare (Main Menu), open the graphics settings, change a setting, start a city, and verify the change is in effect from the first frame.

**Acceptance Scenarios**:

1. **Given** the Main Menu, **When** the player opens the graphics settings and changes a setting, **Then** the menu stays responsive and the change is stored.
2. **Given** a change made at the Main Menu, **When** the player continues or starts a city, **Then** the change is in effect from the first rendered frame.
3. **Given** a change made at the Main Menu, **When** the player quits from the menu without starting a city, **Then** the change is still stored and applies at the next start.

---

### User Story 4 - Safe defaults, corruption-proof, and a reset (Priority: P2)

A player whose settings file went missing, got corrupted, or came from a different version of the game still gets a working game with sensible defaults - and at any time can push Reset and be back to the look the game ships with.

**Why this priority**: A settings file must never be able to brick the game or trap a player in a bad look; it protects the primary stories rather than replacing them.

**Independent Test**: Delete or corrupt the settings file and confirm the game starts with defaults; change settings, use Reset, and confirm the defaults return and persist.

**Acceptance Scenarios**:

1. **Given** a missing settings file, **When** the game starts, **Then** the city is drawn with default graphics and the player can play.
2. **Given** a corrupted or unreadable settings file, **When** the game starts, **Then** it starts with default graphics, the player is not blocked, and the trouble is recorded in the game's log.
3. **Given** a settings file holding entries this game does not know (written by another version), **When** the game starts, **Then** every known setting loads and the unknown entries are ignored.
4. **Given** changed settings, **When** the player uses Reset in the graphics menu, **Then** every setting returns to its default and the defaults persist across a restart.

---

### Edge Cases

- A slider dragged past a setting's valid range clamps to the nearest valid value: no out-of-range value is ever applied or stored.
- A change made at the Main Menu, then the player quits from the menu without starting a city: the change is stored and applies at the next start.
- The city is saved and loaded with non-default graphics settings: the loaded city is exactly the city that would have loaded with default settings - graphics never enter the city.
- The window is resized or the game runs at a different resolution: graphics settings are unchanged.
- At very high window resolutions (1440p or 4K and above), reflections at the default step setting cover less of the screen; the game does not auto-adapt - the player raises the step setting or step count via the menu to restore coverage, and the menu's reflection section explains this trade-off.
- Two game instances on one machine: each keeps the settings it loaded; the last one to store wins the file (coordinating instances is out of scope).
- A setting group the game cannot draw for the current machine (e.g. a setting with no visible effect in the current scene) still shows its stored value and stays adjustable.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The game MUST offer a graphics settings menu reachable from the Main Menu.
- **FR-002**: The same graphics settings menu MUST be reachable from the in-game City (pause) menu while a city runs.
- **FR-003**: The menu MUST expose, at least, these graphics setting groups: screen reflections, shadow quality, bloom/glow, and exposure/tone mapping. The reflection group MUST include an on/off switch, the reflection reach (how far away a building can stand and still mirror), the step setting and the step count (each within the engine's limits), letting players trade reflection quality against speed; thickness and the roughness limits stay hidden at their tuned defaults. Every exposed setting MUST show its current value.
- **FR-004**: While a city runs, changing a setting MUST apply it to the running city immediately, without reloading the city or restarting the game.
- **FR-005**: The game MUST store graphics settings in the player's settings (per machine, as UI settings do today) so they survive a restart.
- **FR-006**: Storing and applying graphics settings MUST NOT alter the city save (WorldState): the city's saved data, its save version and its loaded state are identical whatever the graphics settings are.
- **FR-007**: When no settings file exists, the game MUST start with the default graphics settings.
- **FR-008**: When the settings file is unreadable or malformed, the game MUST start with the default graphics settings, MUST NOT block play, and MUST record the trouble in the game's log.
- **FR-009**: When the settings file holds entries the game does not know, the game MUST load every known setting and ignore the unknown entries.
- **FR-010**: The menu MUST offer a reset action that returns every graphics setting to its default, and the defaults MUST persist.
- **FR-011**: Every setting MUST have a bounded valid range; out-of-range values MUST be clamped or rejected so only in-range values are ever applied or stored.
- **FR-012**: Graphics settings MUST NOT influence the city simulation: the same city on the same seed MUST play out identically whatever the graphics settings are.
- **FR-013**: A setting changed at the Main Menu MUST be in effect from the first rendered frame of the game session that follows.

### Key Entities *(include if feature involves data)*

- **Graphics setting**: one bounded, named player preference controlling how the city is drawn (reflection reach, shadow quality, bloom, exposure, ...). Each has a current value, a default value, and a valid range; settings are grouped for presentation.
- **Graphics settings (the collection)**: the whole set of exposed settings as stored in one place; the unit the menu edits, the reset restores, and the game applies at start.
- **Player settings file**: the per-machine store for the graphics settings (alongside the game's other UI state); created on first store, independent of any city.
- **City save (WorldState)**: the player's city - robots, economy, buildings and their story. Explicitly isolated: it never reads or writes graphics settings.
- **Defaults**: the values the game ships with; what a first-time player sees and what Reset returns to.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A player reaches the graphics settings in at most two interactions from the Main Menu, and in at most two interactions from a running city.
- **SC-002**: An in-game change is visible in the rendered city within one second, with no city reload and no restart.
- **SC-003**: After a normal quit and relaunch, 100% of the settings changed in the previous session are in effect - verified with at least one changed setting in each exposed group.
- **SC-004**: Saving the same city with non-default graphics settings produces saved city data identical to saving it with default settings.
- **SC-005**: With the settings file deleted or corrupted, the game reaches a playable city with default graphics in the same time as a normal start, and the player meets no blocking error.
- **SC-006**: 100% of exposed settings can be returned to their defaults with the reset action, and the reset survives a restart.
- **SC-007**: A first-time player can open the graphics menu, change a setting and see its effect without help within one minute of the menu appearing.

## Assumptions

- "UI settings" means the per-player, per-machine settings store the game already keeps its city save, log and window layout under - not the city save file itself.
- The Main Menu shows no city, so changes made there are stored and take effect when the game session starts; the menu itself stays responsive while they are made.
- The first version exposes the game's rendering controls: screen reflections, shadow quality, bloom/glow, and exposure/tone mapping. Simulation-behaviour settings are out of scope.
- Settings apply to the whole game on one machine: no per-city overrides, no cloud sync, no multiple player profiles.
- One game instance per machine is the expected case; a file clash between two instances (last store wins) is out of scope.
- The city save format and its version are unchanged by this feature - no migration and no new fixture.
- The city simulation is unaffected by graphics settings: the same seed and city play out identically (the project's determinism principle).
- At implementation time the project's requirements registry records these rules as numbered requirement entries (the project's traceability gate); that mapping belongs to planning, not to this specification.
- The rendering engine is updated to the version with the improved reflections (checked against the mirror-street test) before these settings land; the reflection controls ride on that update.
- The shipped default reflection settings are the tested starting values: reflections reach about one kilometre, at 128 steps and 12-pixel stepping. Accepted trade-offs at that quality: thin objects such as lampposts, wires and railings can be missed at long range, and at very high window resolutions the rays cover less of the screen.
