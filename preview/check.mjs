// SPDX-License-Identifier: AGPL-3.0-or-later
import { execFileSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import assert from "node:assert/strict";

const html = readFileSync(new URL("../out/preview/index.html", import.meta.url), "utf8");
const check = `<script>
(async () => {
  const expect = (ok,msg) => {if(!ok) throw Error(msg)};
  expect(tune.length===3,"default");
  byId("new").click();
  expect(!tune.length,"new");
  const press = name => [...byId("keys").children].find(b=>b.textContent===name).click();
  press("C");press("E");press("G");
  expect(editor.value === data.tune.default,"compose");
  tempo.value=120;tempo.onchange();
  byId("duration").value="16";byId("octave").value="6";byId("dot").checked=true;
  byId("rest").click();press("F♯");
  expect(editor.value==="Tune:d=8,o=5,b=120:c,e,g,16p.,16f#6.","score");
  expect(tune.length===5 && tune[3][0]===0 && tune[4][2]===188,"timing");
  byId("remove").click();expect(tune.length===4,"remove");
  byId("undo").click();expect(tune.length===5,"undo");
  editor.value=data.tune.default;editor.oninput();
  expect(tempo.value==="140" && byId("undo").disabled,"paste");
  trigger.value="Startup"; validate();
  await play(-1,"Startup");
  expect(statusLine.textContent.includes("2093 → 2637 → 3136"),"startup");
  trigger.value="Select"; editor.value="Blue:d=16,o=5,b=150:d,p,c#.";validate();
  await play(1,"Select");
  expect(statusLine.textContent.includes("2349 → 2217"),"select");
  editor.value="x:b=0:c";validate();
  expect(byId("listen").disabled && byId("copy").disabled,"bad input");
  document.body.textContent="ESC_PREVIEW_PASS";
})().catch(err=>document.body.textContent="ESC_PREVIEW_FAIL "+err.message);
</script>`;
const dir = mkdtempSync(join(tmpdir(), "sounds-preview-"));
try {
  const page = join(dir, "test.html");
  writeFileSync(page, html + check);
  const dom = execFileSync(process.env.CHROME || "google-chrome", [
    "--headless", "--disable-gpu", "--user-data-dir=" + join(dir, "profile"),
    "--autoplay-policy=no-user-gesture-required", "--virtual-time-budget=3000",
    "--dump-dom", pathToFileURL(page).href,
  ], { encoding: "utf8", timeout: 20000, stdio: ["ignore", "pipe", "pipe"] });
  assert.match(dom, /<body>ESC_PREVIEW_PASS</);
  console.log("Composer and playback checks passed");
} finally {
  rmSync(dir, { recursive: true, force: true });
}
