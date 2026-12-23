# Contract: the render settings file

**Date**: 2026-12-23 | **Feature**: [../spec.md](../spec.md) | **Model**: [../data-model.md](../data-model.md) entity 3

The persistent player file. Format and behaviour are NEE's (`RenderSettings.hpp`,
`external/NEE/src/RenderSettings.cpp`); the game adds the path, the clamps and
the defaults fallback.

## Location

- Path: `UserDataDirectory() / "render-settings.json"` via the new
  `DefaultRenderSettingsPath()` in `app/UserData.hpp`
  (`%LOCALAPPDATA%\Mechapunk\render-settings.json` on Windows,
  `$HOME/Mechapunk/render-settings.json` elsewhere).
- Created on first store; independent of any city. Not under the install
  folder - an update replaces the install and must not touch it (task AJ).

## Format

Prettified JSON written by `SaveRenderSettings` (glaze); keys are the struct
member names; `ToneMapOperator` serialises by name. Shape:

```json
{
  "shadows":      { "resolution": 4096, "pointResolution": 1024 },
  "reflections":  { "enabled": true, "maxSteps": 128, "maxDistance": 1000.0,
                    "roughnessStart": 0.45, "roughnessEnd": 0.75,
                    "thickness": 0.05, "stepScale": 12.0 },
  "bloom":        { "strength": 0.4, "threshold": 1.0, "softKnee": 0.5, "radius": 1.0 },
  "toneMapping":  { "op": "Aces", "exposure": 0.0 }
}
```

The file is a cache of player preferences, not a contract with other software:
a newer version may add keys, an older game must ignore them.

## Read rules (`LoadRenderSettings`, engine-side)

| File state | Result | Log |
|------------|--------|-----|
| Missing | `nullopt` - the game falls back to `GameDefaultRenderSettings()` (FR-007) | silent |
| Malformed / unreadable | `nullopt` - same fallback (FR-008) | `spdlog::warn "Cannot read render settings ..."` (engine-side; the game does not double-log) |
| Valid, some keys missing | missing keys keep the defaults' values (partial load) | silent |
| Valid, unknown keys | unknown keys ignored (`error_on_unknown_keys = false`), known keys loaded (FR-009) | silent |
| Valid but out of range (hand-edited) | engine loads it as-is; **the game clamps into the ranges** (data-model entity 2) before applying or storing | silent |

## Write rules (`SaveRenderSettings`, engine-side)

- Called on every change: slider/combo edit, reset (FR-005, store-on-change,
  research R4).
- Write failure logs `spdlog::warn` and returns false; the session keeps
  running with the in-memory value (no blocking error, FR-008 spirit).
- Two instances on one machine: last store wins; coordination out of scope
  (spec edge case).

## Isolation

The file is never read by simulation, save or load code. `WorldState` contains
no reference to it; the save format and version are unchanged (FR-006,
constitution Principle III).
