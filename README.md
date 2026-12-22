# Sounds (`sounds`)

## Goggles 3

Choose how the goggles' button clicks sound and how loud the buzzer is: More → tinkerglass →
Mods → Sounds. Settings: **Melody / Mute**, **Buzzer volume** and **Apply to all sounds**.

| Choice | Move | Select | Back |
|---|---|---|---|
| Original | stock | stock | stock |
| Soft click | short, quiet click | rounder click | a little lower |
| Chime | single soft note | two notes, rising | two notes, falling |
| Bubble | short glide up | glide up | glide down |
| Wood | quick knock | marimba-like knock that dies away | the same, lower |
| Tick | very quiet high tick | tick | lower tick |
| Off | silent | silent | silent |

Default: Wood at 50 % volume (the slider: 100 % = as designed, Original at 100 % is exactly stock). Each set also has its own "connected" chime. Warnings (low battery, overheating, weak signal,
…), recording and every other sound keep their stock pattern in every choice. A new choice
applies at once and plays once as a preview; no restart.

**Apply to all sounds** (on by default): the volume and Off apply to every buzzer sound, not only the
buttons, so warnings are as loud as the clicks and Off makes the goggles silent, low-battery
warnings included. Turn it off to keep every other sound at the stock volume and never silent.

How it works: the mod interposes `buzzer_play` (libapp_util.so) in `dji_glasses` and plays its
note lists ([patterns.h](patterns.h)) through DJI's own `BuzzerManager::playBack`, so the
buzzer is driven exactly as the stock UI drives it. For Apply to all sounds it also wraps
`gs_buzzer_playback`, the one function every note of DJI's player ends in, and scales the
duty of DJI's notes there (or sleeps through them for Off). Details and the options considered:
[docs/architecture.md](https://github.com/tinkerglass-org/tinkerglass/blob/main/docs/architecture.md#sounds).

Experimental until it has been checked on the goggles ([docs/safety.md](https://github.com/tinkerglass-org/tinkerglass/blob/main/docs/safety.md)).

## Goggles N3 development

The N3 build customizes Move, Select and Back only. Connection sounds and alerts
stay with the stock player even when Off is selected. Apply to all sounds has no
effect on N3. The manifest still lists Goggles 3 only, pending the
[hardware checks](docs/safety.md).

With this checkout in `mods-external/sounds` under Tinkerglass core 63d0d18d,
run from the core root on Linux with Node 24, a C compiler and the Android NDK.

```sh
pnpm exec node --import tsx --import ./host/leftovers.ts --test mods-external/sounds/test/*.test.ts
pnpm tg dev build --platform=zv300 --only=sounds --out=out/n3
```

For an optional AArch64 Linux run, put `aarch64-linux-gnu-gcc` and
`qemu-aarch64` on PATH. Set `SOUNDS_ARM_SYSROOT` to the absolute root of
a Debian-style cross toolchain containing `usr/aarch64-linux-gnu/lib`.
For system packages this root is usually `/`. From the core root run

```sh
SOUNDS_ARM_SYSROOT=/ pnpm exec node --import tsx --import ./host/leftovers.ts --test mods-external/sounds/test/lookup.test.ts
```

This runs the driver, mod and simulated player as ARM64 Linux binaries.
Android library loading and physical buzzer behavior still need device checks.

## Preview on a computer

Run `node preview/build.mjs` from this checkout with Node 24 and a C compiler
available as `cc`. Open `out/preview/index.html` in a browser. Select a melody
and press Move, Select or Back. Start with low speaker volume.
Enable **Match Tinkerglass console keys** to hear the Select pattern for
all three actions, as requested by the current Tinkerglass console.

The generator uses the N3 navigation rules in `patterns.h` at each volume step.
The page synthesizes the fundamental frequency of each note with a short decay.
It works offline, has no USB access and cannot measure buzzer loudness or verify
hardware playback.
