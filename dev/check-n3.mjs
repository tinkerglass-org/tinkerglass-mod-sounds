// SPDX-License-Identifier: AGPL-3.0-or-later
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

const archive = resolve(process.argv[2]);
const entry = path => execFileSync("unzip", ["-p", archive, path]);
const { manifest } = JSON.parse(entry("release.json"));
assert.equal(manifest.id, "sounds");
assert.deepEqual(manifest.platforms, { zv300: "1.0.900" });
assert.equal(manifest.maturity, "alpha");
assert.equal(manifest.default, false);
assert.equal(manifest.config.trigger.default, "Off");
assert.equal(Object.hasOwn(manifest.config, "all"), false);

const dir = mkdtempSync(join(tmpdir(), "sounds-check-"));
try {
  const so = join(dir, "sounds.so");
  writeFileSync(so, entry("files/mods/sounds/sounds.so"));
  // A correct manifest alone cannot rule out a Goggles 3 library in the archive.
  const symbols = execFileSync("readelf", ["--dyn-syms", "--wide", so], { encoding: "utf8" });
  assert.match(symbols, /FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+buzzer_play$/m);
  assert.doesNotMatch(symbols, /\bgs_buzzer_playback\b/);
  console.log("N3 alpha defaults and exported symbols verified for", manifest.version);
} finally {
  rmSync(dir, { recursive: true, force: true });
}
