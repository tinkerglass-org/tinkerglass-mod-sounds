import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { resolve } from "node:path";
import { linuxC } from "../../../host/testing.ts";
import { tmpDir } from "../../../host/leftovers.ts";

for (const flat of [false, true]) {
  const name = flat ? "N3 navigation, mute and stock alert forwarding" : "G3 stock alert forwarding";
  linuxC.test(name, () => {
    const dir = tmpDir("sounds-lookup-");
    const sdk = resolve(import.meta.dirname, "../../../device/sdk");
    const cc = (...args: string[]) => execFileSync("cc", ["-std=gnu11", "-Wall", "-Wextra", "-Werror", ...args],
      { cwd: import.meta.dirname });
    try {
      const driver = flat ? ["-DTG_FLAT=1", "navigation_driver.c"] : ["lookup_driver.c"];
      cc("-D_GNU_SOURCE", "-DTG_HOST", "-I", sdk, ...driver, "-o", dir + "/lookup", "-ldl", "-pthread", "-lm");
      const modes = [["-DNO_MANAGER"], []];
      if (flat) modes.push(["-DNULL_MANAGER"]);
      for (const [mode, flags] of modes.entries()) {
        cc("-shared", "-fPIC", ...flags, "buzzer_fixture.c", "-o", dir + "/fixture.so");
        const args = [dir + "/fixture.so", String(mode)];
        execFileSync(dir + "/lookup", args, { timeout: 5000 });
        if (flat && mode === 1) {
          execFileSync(dir + "/lookup", args, { timeout: 5000, env: { ...process.env, QUICK_UNMUTE: "1" } });
        }
      }
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  });
}
