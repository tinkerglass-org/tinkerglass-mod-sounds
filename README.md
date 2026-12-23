# Sounds (`sounds`)

## ESC-style custom tune

Choose **Custom tune** in Sounds, then paste a single Bluejay-style RTTTL
track into **RTTTL melody**. Try `Tune:d=8,o=5,b=140:c,e,g`.

- **Off** keeps your usual click set. This is the default.
- **Startup** plays once when the Sounds player becomes available in each
  Tinkerglass session. Restarting Tinkerglass starts another session.
- **Select** replaces Select clicks. The current Tinkerglass console requests
  Select for all its buttons. DJI menus can request Move and Back separately.

Melody / Mute set to Off silences custom playback. A new click or a stock
alert cancels the rest of the tune. A tone already playing can finish.
Invalid scores fall back to normal clicks. Physical alert timing needs testing.

Use a name, defaults and notes separated by colons. The defaults are duration
`d=4`, octave `o=6` and tempo `b=63`. Notes support sharps, dots, explicit
octaves and rests (`p`). Use powers of two from 1 to 64 for duration, octaves
3–8 and 25–900 BPM. The player shifts pitches by octaves into the buzzer range.
Use up to 95 printable ASCII characters and 32 steps, 8–1000 ms per step and
four seconds of written music. Hardware gaps can extend playback slightly.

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
stay with the stock player even when Off is selected. The N3 alpha omits Apply to all sounds
and ignores saved values for that setting. The manifest still lists Goggles 3 only, pending the
[hardware checks](docs/safety.md).

With this checkout in `mods-external/sounds` under Tinkerglass core 63d0d18d,
run from the core root on Linux with Node 24, a C compiler, unzip, readelf and the Android NDK.

```sh
pnpm exec node --import tsx --import ./host/leftovers.ts --test mods-external/sounds/test/*.test.ts
node mods-external/sounds/dev/n3-alpha.mjs
pnpm tg dev check --dir=mods-external/sounds/out/n3-alpha --target=n3 --strict
pnpm tg dev pack --dir=mods-external/sounds/out/n3-alpha --platform=zv300
pnpm tg dev check --release=out/tinkerglass-mod-zv300.zip --target=n3 --strict
node mods-external/sounds/dev/check-n3.mjs out/tinkerglass-mod-zv300.zip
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
available as `cc`. The RTTTL parser also needs Clang with WebAssembly support
and wasm-ld. Set `WASM_CC` to an absolute Clang path if needed. Open `out/preview/index.html` in a browser. Select a melody
and press Move, Select or Back. Start with low speaker volume.
To compose a melody, choose **New tune**, set BPM and tap the notes in order.
Length, Octave and Dotted apply to the next notes you add. Use **+ Rest**
for a pause. **Undo** reverses button edits until you type or paste a score.
Choose **Play tune** to listen and **Copy RTTTL** to keep the result before
closing the page. The preview runs locally and edits are temporary.

Enable **Match Tinkerglass console keys** to hear the Select pattern for
all three actions, as requested by the current Tinkerglass console.

The generator uses the N3 navigation rules in `patterns.h` at each volume step.
The page synthesizes the fundamental frequency of each note with a short decay.
It works offline, has no USB access and cannot measure buzzer loudness or verify
hardware playback.

### Reproduce the composer checks

Run these commands from the Sounds checkout using Node 24, a C compiler,
Clang with the wasm32 target, wasm-ld and Chrome. Set `CHROME` to the browser
executable if it is named differently on your system.

```sh
node preview/build.mjs
node preview/check.mjs
```

Open `out/preview/index.html` to compose offline. The generated page embeds
the same C parser as the mod through WebAssembly. The browser synthesizes
the pitches, so actual loudness and buzzer timing require the
[hardware checks](docs/safety.md).

### Example scores

| Score | What to listen for |
| --- | --- |
| `Tune:d=8,o=5,b=140:c,e,g` | Three rising notes |
| `Click:d=16,o=5,b=150:d` | One short Select tone |
| `Blue:d=16,o=5,b=150:d,p,c#.` | A rest followed by a dotted sharp |

The parser accepts one monophonic track. A whole phrase shifts by octaves
when it fits the buzzer range. Wider melodies can fold individual pitches
into a different octave. The app stores the RTTTL text, so keep a copy of
the original score if you plan to edit it later.
