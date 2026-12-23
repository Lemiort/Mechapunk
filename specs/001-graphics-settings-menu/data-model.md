# Phase 1 Data Model: Graphics Settings Menu

**Date**: 2026-12-23 | **Inputs**: [spec.md](./spec.md) Key Entities, [research.md](./research.md)

The feature's data is small and lives entirely in the view layer. Nothing
here is `WorldState`, nothing is `SimSettings`; the model below maps 1:1 onto
code so the tasks phase can size the work.

## Entities

### 1. Graphics setting (one control)

One bounded, named player preference. In code, each exposed setting is a field
of an existing NEE struct - the game adds no new setting type, only the
presentation rules around the field:

| Control (menu label) | Field | Type | Default (shipped) | Valid range |
|----------------------|-------|------|-------------------|-------------|
| Reflections: Enabled | `reflections.enabled` | bool | `true` | - |
| Reflections: Reach (m) | `reflections.maxDistance` | float | `1000.0` | 10 .. 5000 |
| Reflections: Step size (px) | `reflections.stepScale` | float | `12.0` | 1 .. 32 |
| Reflections: Step count | `reflections.maxSteps` | int | `128` | 8 .. 128 (engine cap `kMaxSteps`) |
| Shadows: Resolution | `shadows.resolution` | int | `4096` | {512, 1024, 2048, 4096} |
| Shadows: Point resolution | `shadows.pointResolution` | int | `1024` | derived: `resolution / 4` |
| Bloom: Strength | `bloom.strength` | float | `0.4` | 0 .. 0.5 |
| Bloom: Threshold | `bloom.threshold` | float | engine default | 0 .. 4 |
| Bloom: Radius | `bloom.radius` | float | engine default | 0.5 .. 3 |
| Tone mapping: Operator | `toneMapping.op` | enum | `Aces` | {None, Reinhard, ACES} |
| Tone mapping: Exposure (EV) | `toneMapping.exposure` | float | `0.0` | -4 .. +4 |

Hidden at tuned defaults (not stored-tunable, still stored/persisted):
`reflections.thickness` (0.05), `reflections.roughnessStart` (0.45),
`reflections.roughnessEnd` (0.75).

### 2. RenderSettings (the collection)

NEE's `RenderSettings` struct - `shadows`, `reflections`, `bloom`,
`toneMapping` - is the unit the menu edits, the reset restores, the file
stores, and the game applies at start. The game's shipped collection is
`GameDefaultRenderSettings()` (pure, header-inline in
`app/GraphicsSettings.hpp`): the table's default column above, built from the
values `app/GameRenderer.cpp` sets at boot today plus the user's tested SSR
starting values.

Validation rules (FR-011):
- Widget level: ImGui sliders/combo bounds make out-of-range input impossible.
- Load level: values read from the file are clamped once into the table's
  ranges, so a hand-edited or foreign file cannot install an out-of-range
  value.
- Reset: replaces the whole collection with `GameDefaultRenderSettings()`.

### 3. Settings file (player settings)

`render-settings.json` under `UserDataDirectory()`
(`%LOCALAPPDATA%\Mechapunk` on Windows), path from the new
`DefaultRenderSettingsPath()` in `app/UserData.hpp`. Written by NEE's
`SaveRenderSettings` (prettified JSON, glaze; keys = struct member names,
`ToneMapOperator` by name), read by `LoadRenderSettings`. Contract detail:
[contracts/render-settings-file.md](./contracts/render-settings-file.md).

Lifecycle / state transitions:

```text
(no file)            --first store-->            file exists
file exists, valid   --load at start-->          RenderSettings (clamped) applied
file exists, malformed --load at start-->        defaults applied + engine logs a warning
file exists, unknown keys --load at start-->     known keys loaded, unknown ignored
any state            --Reset button-->           defaults applied + stored
any state            --every change-->           stored (store-on-change)
```

### 4. The two hosts

| Host | Value initialised from | On change | Renderer apply |
|------|----------------------|-----------|----------------|
| `Game` (constructor) | `LoadRenderSettings(path, GameDefaultRenderSettings())`, `value_or` defaults | `renderer_.SetRenderSettings(...)` then store | yes - immediate, next frame |
| `MainMenu` | same load, same fallback | store only | none - no renderer exists; the next `Game` start loads the file |

Invariant: within one session only one host is alive (the menu closes before
the boot constructs the game - `app/main.cpp` lines 116-137), and both read
the same file at start, so they cannot disagree.

### 5. City save (WorldState) - explicitly not an entity here

Isolation rule (FR-006, FR-012, constitution Principles I and III): no
graphics setting is read or written by simulation, save or load code; no save
field, no `kCurrentSaveVersion`/`kGameVersion` change, no fixture change. The
same seed plays out identically whatever the settings are.

## Relationships

```text
GraphicsSettings (view-layer owner, one per host)
  ├── holds      RenderSettings (value; defaults from GameDefaultRenderSettings)
  ├── edits via  the menu controls (table 1 ranges)
  ├── applies via GameRenderer::SetRenderSettings -> NEE ApplyRenderSettings
  │              (Game host only; MainMenu has no renderer)
  └── stores via StoreGraphicsSettings -> render-settings.json
```

## Testable pure surface (header-inline, `MainMenu.hpp` style)

- `GameDefaultRenderSettings()` - the shipped collection (table defaults).
- Clamp helpers per numeric range (table 1).
- `LoadGraphicsSettings()` / `StoreGraphicsSettings(settings)` - thin wrappers
  over NEE's load/save with `DefaultRenderSettingsPath()`; the load wrapper
  applies the clamps and the defaults fallback.

These are what `tests/GraphicsSettingsTests.cpp` exercises without a window;
the ImGui body is verified by build plus the user in the game (quickstart.md).
