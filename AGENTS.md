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
