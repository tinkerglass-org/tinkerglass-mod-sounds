import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { resolve } from "node:path";
import { linuxC } from "../../../host/testing.ts";
import { tmpDir } from "../../../host/leftovers.ts";

linuxC.test("local buzzer library forwards warnings with and without BuzzerManager", () => {
  const dir = tmpDir("sounds-lookup-");
  const sdk = resolve(import.meta.dirname, "../../../device/sdk");
  const cc = (...args: string[]) => execFileSync("cc", ["-std=gnu11", "-Wall", "-Wextra", "-Werror", ...args],
    { cwd: import.meta.dirname });
  try {
    cc("-D_GNU_SOURCE", "-DTG_HOST", "-I", sdk, "lookup_driver.c", "-o", dir + "/lookup", "-ldl", "-pthread", "-lm");
    for (const active of [0, 1]) {
      cc("-shared", "-fPIC", ...(active ? [] : ["-DNO_MANAGER"]), "buzzer_fixture.c", "-o", dir + "/fixture.so");
      execFileSync(dir + "/lookup", [dir + "/fixture.so", String(active)], { timeout: 5000 });
    }
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});
