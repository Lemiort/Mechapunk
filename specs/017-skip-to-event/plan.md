# Implementation Plan: Skip to a Robot's Next Event

**Branch**: `017-skip-to-event` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)

## Summary

The host holds its worker and asks for one single step after another until the robot's stage changes or its history gets news. `PublishPolicy` has the states of a skip.

## Technical Context

**Language/Version**: C++23

**Storage**: none; the save version stays 103

**Testing**: GoogleTest (`tests/SkipTests.cpp`)

**Constraints**: NEE is not changed; every file under 10,000 tokens, every module under 25,000

## Constitution Check

- Determinism, money, saves, no teleporting: the simulation takes its ordinary steps. Pass.
- Requirements registered: REQ-351. Pass.
- Small modules: the tests have a module of their own. Pass.

## Decisions

- **Single steps, not a high speed**: at the highest speed the worker takes up to 4000 minutes in one go and a pause comes only after them, which would run past the event.
- **Back to the player's pause or speed**, not always a pause: who watches at x1 sees the robot set off.
