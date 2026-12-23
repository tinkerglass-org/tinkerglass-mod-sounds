// SPDX-License-Identifier: AGPL-3.0-or-later
// Stage a local test build separately from the published release manifest.
import { copyFileSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";

const root = resolve(import.meta.dirname, "..");
const dir = resolve(root, "out/n3-alpha");
const manifest = JSON.parse(readFileSync(resolve(root, "mod.json"), "utf8"));
manifest.platforms = { zv300: "1.0.900" };
manifest.version += "-n3.alpha.2";
manifest.maturity = "alpha";
manifest.default = false;
manifest.name = "Sounds (N3 alpha)";
manifest.summary = "Experimental navigation sounds and RTTTL playback for Goggles N3 firmware 01.00.0900.";
manifest.description = "For bench testing only. Hardware playback and warning audibility are unverified. Move, Select and Back use the selected sounds. The stock player handles alerts and connection sounds.";
manifest.capabilities = ["plays navigation tones and optional RTTTL melodies through the buzzer"];
// The release screenshots show Goggles 3 controls that the N3 omits.
delete manifest.images;
delete manifest.config.all;
manifest.config.sound.help = "Choose Move, Select and Back sounds. Off also silences custom tunes.";
manifest.config.volume.help = "Adjust navigation and melody volume. Original at 100% uses stock clicks.";
mkdirSync(dir, { recursive: true });
for (const file of ["sounds.c", "patterns.h", "rtttl.h", "LICENSE", "NOTICE"])
  copyFileSync(resolve(root, file), resolve(dir, file));
writeFileSync(resolve(dir, "mod.json"), JSON.stringify(manifest, null, 2) + "\n");
console.log(dir);
