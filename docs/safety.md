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
  at stock volume with Off selected. Stop if Apply to all sounds appears on N3.
  This control belongs to the Goggles 3 build.
- Stop on any missing warning, UI stall or unexpected sound. Verify stock
  behavior after stopping and power cycling.
- Record firmware, core revision, mod revision and observations without device
  identifiers. Review the settings labels and release SDK before enabling N3.

## Custom tune checks

Custom tune defaults to Off. Startup refers to one Tinkerglass session.
Select replaces a navigation click, including the clicks the Tinkerglass
console maps to Select. The normal volume slider scales tune playback.
On N3 the stock player handles connection sounds, warnings and repeated calls.

The worker copies the score before playback. Another click, mute or a
forwarded stock sound cancels the queued tune and subsequent notes. The
current note or rest can take up to one second to finish. The simulated
player verifies forwarding and cancellation. The actual buzzer may handle
overlapping requests differently.

With the aircraft off and volume low, record the result of each check.

| Check | Expected result | Hardware result |
| --- | --- | --- |
| Start with Custom tune Off | Navigation uses the selected stock or preset clicks | Pending |
| Start with Startup selected | One tune after player initialization, none on a settings refresh | Pending |
| Pick Select and use DJI menus | Select plays the tune. Move and Back keep their assigned sounds | Pending |
| Enter invalid RTTTL | Regular navigation clicks remain available | Pending |
| Mute during a tune | Remaining notes stop after the current step | Pending |
| Simulate a warning during a tune on the bench | Warning stays audible at stock volume on N3 | Pending |
| Stop the session and power cycle with auto-start off | Stock UI and sounds return | Pending |

## Local N3 alpha

Run `node dev/n3-alpha.mjs` from the Sounds checkout to stage a separate
manifest and sources under `out/n3-alpha`. From the SDK checkout, run
`pnpm tg dev pack --dir=mods-external/sounds/out/n3-alpha --platform=zv300`
when the mod is checked out at that path. The public manifest stays unchanged.

Version 1.3.1-n3.alpha.1 passed strict N3 source and archive checks with
SDK checkout 63d0d18d. The archive reader at 52e7838f accepted the ZIP.
Firmware matching accepted N3 01.00.0900 and rejected N3 01.00.0901 and
Goggles 3 01.00.1600. Custom tune defaults to Off. The alpha omits Apply
to all sounds. Playback and warning audibility still need bench testing.

In 1.3.1-n3.alpha.2 the Linux N3 fixture holds a preset note, queues a
second click and forwards a stock warning. After the held note finishes,
neither the remaining preset nor the queued click plays. A later Move
still works. This checks ordering only. An in-progress note cannot be
interrupted and the fixture cannot measure physical warning audibility.
