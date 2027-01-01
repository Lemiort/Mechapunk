# Implementation Plan: Lifts Come When Called

**Branch**: `019-lifts-by-call` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

The cars become saved state (`Lift`) and run as events, one floor at a time, for the minute after each tick. Calls are read from the robots' routes. When a robot gets out, the rest of its route moves to that minute.

## Technical Context

**Language/Version**: C++23

**Storage**: save version 104: `WorldState::lifts`, `RouteStep::boards`

**Testing**: GoogleTest (`tests/ElevatorTests.cpp`, `tests/LiftTests.cpp`, `tests/NavigationTests.cpp`)

**Constraints**: NEE is not changed; every file under 10,000 tokens, every module under 25,000

## Constitution Check

- Determinism: calls are taken by minute and robot id, and the cache is rebuilt from the saved routes. Pass.
- Saves: version 104 with a new fixture. Pass.
- No teleporting: a robot arrives no earlier than the minute after it got out. Pass.
- Requirements registered: REQ-354, REQ-355. Pass.

## Decisions

- **Each tick runs the minute after it.** Robots only set off on ticks, so every call of that minute is known, and the view has the real movement of the minute it draws.
- **Only buildings with somebody waiting or a car moving are looked at**, so idle lifts cost nothing.
- **The second car's doors**: which car comes is known only from the minute of the call, so the view walks a robot to the first car's doors and then over to its own (`LiftApproachOf`).
- **A robot calls when it is at the doors**: 30 s through the lobby, 6 s across a hall (`nav.elevatorLobbySeconds`, `nav.elevatorHallSeconds`). Called from the street door, an idle car left before anyone could reach it.
- **Who gets in is settled when the doors open**, and for those who call while they stand open at once, so the view can show them stepping in.
- **Choice by the usual wait, plan by the worst** (`LiftMinutes`).
- **A late or early lift replans only the metro part**; without a train the later steps just move. A ticket is paid even if the robot has to walk in the end.
