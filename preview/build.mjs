// SPDX-License-Identifier: AGPL-3.0-or-later
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import assert from "node:assert/strict";

const root = resolve(import.meta.dirname, "..");
const output = resolve(root, "out/preview");
mkdirSync(output, { recursive: true });
const bin = resolve(root, "out/notes");
execFileSync("cc", ["-std=gnu11", "-DTG_FLAT=1", "-Wall", "-Wextra", "-Werror",
  resolve(root, "preview/notes.c"), "-o", bin, "-lm"]);
const notes = JSON.parse(execFileSync(bin, { encoding: "utf8" }));
const { sound, volume, tune } = JSON.parse(readFileSync(resolve(root, "mod.json"), "utf8")).config;
assert.equal(notes.length, sound.options.length);
for (const [i, levels] of notes.entries()) {
  assert.equal(levels.length, 1 + (volume.max - volume.min) / volume.step);
  for (const actions of levels) {
    assert.equal(actions.length, 3);
    for (const pattern of actions) {
      assert.equal(pattern.length === 0, sound.options[i] === "Off");
      for (const [hz, duty, ms] of pattern) {
        assert(hz >= 0 && hz <= 5000 && duty >= 0 && duty <= 50 && ms > 0);
      }
    }
  }
}
const wasm = resolve(output, "tune.wasm");
execFileSync(process.env.WASM_CC || "clang", ["--target=wasm32", "-Oz", "-nostdlib", "-fno-builtin",
  "-Wl,--no-entry", "-Wl,--export=input", "-Wl,--export=score", "-Wl,--export=parse",
  resolve(root, "preview/tune.c"), "-o", wasm]);
const parser = readFileSync(wasm).toString("base64");
const data = JSON.stringify({ notes, sound, volume, tune, parser }).replaceAll("<", "\\u003c");
const html = readFileSync(resolve(root, "preview/index.html"), "utf8");
writeFileSync(resolve(output, "index.html"), html.replace("/*DATA*/", () => data));
console.log("Built", resolve(output, "index.html"));
