# Contract: the Graphics Settings menu

**Date**: 2026-12-23 | **Feature**: [../spec.md](./spec.md) | **Model**: [../data-model.md](../data-model.md) entities 1-4

The player-facing surface. One window, two entry points, one behaviour set.
Plain Dear ImGui in the project's style (`theme::BeginPanel`/`EndPanel` from
`app/UiTheme.hpp`, unique ids per the guide's pitfall note).

## Entry points (FR-001, FR-002, SC-001)

| Where | Control | Reaches the menu in |
|-------|---------|---------------------|
| Main Menu (`app/MainMenu.cpp`, `DrawFrame`) | "Graphics" button in the button column | 1 click |
| City panel (`app/GamePanels.cpp`) | "Graphics..." button beside "Statistics" | 1 click |
| In game, any time | F2 key (`Game::Key`, `app/GameWindow.cpp`) | 1 keypress |

The window toggles open/closed; closing does not store anything extra (every
change was already stored - file contract).

## Window layout

A themed panel titled "Graphics Settings" with four labelled sections and a
footer. Each control shows its current value (FR-003); ranges and defaults are
data-model entity 1.

1. **Screen-space reflections**
   - Enabled checkbox.
   - Reach slider (10 .. 5000 m, default 1000).
   - Step size slider (1 .. 32 px, default 12).
   - Step count slider (8 .. 128, default 128).
   - A disabled-style explanatory line: steps are pixels, the march stops at
     128 steps, so at very high window resolutions the rays cover less of the
     screen - raise the step size or step count to restore coverage
     (clarification Q2; no auto-adaptation).
   - Thickness and the roughness band are not shown (hidden at tuned
     defaults, clarification Q1).
2. **Shadows**
   - Resolution combo {512, 1024, 2048, 4096}, default 4096; point resolution
     follows as `resolution / 4` (research R8).
3. **Bloom**
   - Strength (0 .. 0.5, default 0.4), Threshold (0 .. 4, default 1.0),
     Radius (0.5 .. 3, default 1.0) - the ranges shipping today in the City
     panel's Display header, which this menu replaces as their home.
4. **Tone mapping**
   - Operator combo {None (clamp), Reinhard, ACES}, default ACES;
     Exposure slider (-4 .. +4 EV, default 0.0) - likewise moved from the
     Display header.
5. **Footer**: "Reset to defaults" button - restores every setting to
   `GameDefaultRenderSettings()` and stores (FR-010, SC-006).

## Behaviour

| Event | Behaviour | Requirement |
|-------|-----------|-------------|
| Any control change (in game) | Value applied through `GameRenderer::SetRenderSettings` -> NEE `ApplyRenderSettings` (effective next frame), then stored | FR-004, SC-002 |
| Any control change (Main Menu) | Stored only; the next game start loads the file | FR-013, US3 |
| Reset | Defaults applied + stored (both hosts) | FR-010 |
| Slider dragged past a bound | ImGui clamps; loaded values clamped once at load | FR-011, edge case 1 |
| Out-of-range value from a foreign file | Clamped before apply or store | FR-011 |
| Window resize / resolution change | Settings unchanged; no auto-adapt | edge cases 4-5 |
| City save/load with non-default settings | Save bytes identical to default-settings save | FR-006, SC-004 |

## Non-behaviour

- No simulation setting is exposed (spec Assumptions): the menu never writes
  `SimSettings`, `WorldState` or the save.
- No per-city overrides, no profiles, no cloud sync, no multi-instance
  coordination (spec Assumptions).
- The menu does not pause or step the city: US1 scenario 2 - simulation state
  is untouched while the menu is open.
- Agents do not drive or screenshot the window; acceptance of feel and look is
  the user's in the game (quickstart.md).

## Code surface

- `app/GraphicsSettings.hpp` - pure: `GameDefaultRenderSettings()`, clamp
  helpers, `LoadGraphicsSettings()`/`StoreGraphicsSettings()`, class
  declaration (header-inline pure parts, `MainMenu.hpp` style).
- `app/GraphicsSettings.cpp` - the window body (ImGui), compiled into the
  `mechapunk` executable only.
- `app/GameRenderer.hpp/.cpp` - `SetRenderSettings(const RenderSettings&)`
  passthrough.
- Hosts: `Game` (owns the instance, applies on change, F2) and `MainMenu`
  (owns the instance, stores only).
