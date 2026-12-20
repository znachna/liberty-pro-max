# Liberty Pro Max development

## Development and fixes

- Trace the existing behavior before editing. List the affected modes and
  the intended result. Preserve working paths and stored settings.
- For new features and behavior changes, draft the proposal and ask the
  developer specific questions before implementing it. Wait for a decision
  unless the developer has delegated that choice. Explain assumptions
  and impact before coding and when handing off the result.
- Read the project documentation below, identify affected dependencies
  and record regression cases in the test matrix before changing code.
- Test both normal behavior and recovery from interrupted input. Record
  findings, verification limits and follow-up checks.

## Local mapping

- Read [device behavior and recovery](docs/install-devices.md), [build instructions](docs/building.md),
  [options](docs/fixes-and-options.md) and [known issues](docs/known-issues.md).
- Trace input from the game snapshot through shared layout rules, UIKit, the virtual pad
  and the game consumer. Check saved positions, defaults, translations and fallback
  layouts. Apply a shared behavior change to every mode that consumes it.
- Treat the app container, launcher preferences, saves, game data and mods as stored
  state. This port has no LMS database or release pipeline.
- Maintain the [touch test matrix](docs/touch-tests.md) for iPad changes. Test loss
  of input and recovery. Separate automated checks from tests performed on a device.
- Keep game files, device reports, signing material and save backups out of Git.

## Verify touch commands before shipping

- For every changed touch action, trace the native command from the game's
  own prompts and actual input consumer through the active control profile.
  Record the evidence and expected output in docs/touch-tests.md before coding.
  An icon, a generic controller diagram or another vehicle's binding alone
  is insufficient. Split the matrix by model, seat, episode, state and
  control scheme wherever the command or availability differs.
- Use one binding decision for input and hints, including remapping. Check
  the final virtual pad button or axis after remapping, plus release, loss
  of focus, mode changes and an unsupported or conflicting action. For
  pointer input, check the hit point and press/release observed by the
  game. A layout or visibility test alone does not verify an action.
- Make each reported failure a regression test. Derive its expectation
  independently of the implementation. For example, Annihilator guns and
  Buzzard rockets use VEH_ATTACK2, while Buzzard guns use VEH_HANDBRAKE_ALT.
  Keep automated results separate from device verification. Report the
  observed in-game effect on the relevant model or mark it unverified.
