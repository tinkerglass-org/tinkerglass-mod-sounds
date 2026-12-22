# Sounds on Goggles N3

On firmware 01.00.0900 the core-only session passed start, stop and menu
checks. A read-only check found the buzzer and playback entry points.
Custom playback, alert audibility and recovery with Sounds remain unverified.

The Linux fixture simulates a privately loaded player, including late loading.
The first call used to discover a late player stays stock. If the manager
returns null, the triggering click may be silent and subsequent calls revert
to stock. Muting cannot stop a note already playing.

## Before declaring zv300 support

Use a maintainer-approved bench setup with the aircraft off and automatic
startup disabled. The N3 lacks the RAM trial available on Goggles 3.
Confirm a recovery procedure before installing any test build.

- Record stock navigation and connection sounds for comparison.
- Check Move, Select and Back in both menus at low volume. Verify the preview,
  quick mute and unmute, then Original at 100%.
- Confirm connection sounds and a safely simulated stock warning remain audible
  at stock volume with Off selected and after changing Apply to all sounds.
- Stop on any missing warning, UI stall or unexpected sound. Verify stock
  behavior after stopping and power cycling.
- Record firmware, core revision, mod revision and observations without device
  identifiers. Review the settings labels and release SDK before enabling N3.
