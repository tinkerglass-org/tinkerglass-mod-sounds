// SPDX-License-Identifier: AGPL-3.0-or-later
import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { resolve } from "node:path";
import { linuxC } from "../../../host/testing.ts";
import { tmpDir } from "../../../host/leftovers.ts";

const sysroot = process.env.SOUNDS_ARM_SYSROOT;
const compiler = sysroot ? "aarch64-linux-gnu-gcc" : "cc";
const target = sysroot ? ["--sysroot=" + sysroot, "-static-libgcc"] : [];

for (const flat of [false, true]) {
  const name = flat ? "N3 navigation, mute and stock alert forwarding" : "G3 stock alert forwarding";
  linuxC.test(name, () => {
    const dir = tmpDir("sounds-lookup-");
    const device = resolve(import.meta.dirname, "../../../device");
    const sdk = resolve(device, "sdk"), ui = resolve(device, "lib/ui"), common = resolve(device, "runtime/common");
    const cc = (...args: string[]) => execFileSync(compiler, [...target, "-std=gnu11", "-Wall", "-Wextra", "-Werror",
      "-D_GNU_SOURCE", "-DTG_HOST", ...(flat ? ["-DTG_FLAT=1"] : []), "-I", sdk, ...args],
      { cwd: import.meta.dirname });
    try {
      const mod = dir + "/sounds.so", fixture = dir + "/player.so";
      cc("-shared", "-fPIC", "-fvisibility=hidden", "../sounds.c", "-o", mod, "-ldl", "-pthread", "-lm");
      const extra: string[] = [];
      if (flat) {
        execFileSync(compiler, [...target, "-std=gnu11", "-DTG_HOST", "-ffunction-sections", "-I", sdk,
          "-c", resolve(common, "tgc.c"), "-o", dir + "/tgc.o"], { stdio: "pipe" });
        extra.push("-ffunction-sections", "-Wl,--gc-sections", resolve(ui, "ui.c"), dir + "/tgc.o");
      }
      // Load Sounds at startup so RTLD_NEXT sees the same ordering as a preloaded mod.
      cc("-I", ui, "-I", common, "-I", resolve(device, "core/display"), "navigation_driver.c", ...extra,
        "-Wl,--no-as-needed", mod, "-Wl,--as-needed",
        "-o", dir + "/lookup", "-ldl", "-pthread", "-lm");
      const modes = [["-DNO_MANAGER"], []];
      if (flat) modes.push(["-DNULL_MANAGER"]);
      for (const [mode, flags] of modes.entries()) {
        cc("-shared", "-fPIC", ...flags, "buzzer_fixture.c", "-o", fixture);
        const args = [mod, fixture, String(mode)];
        const env = { ...process.env, TG_ROOT: dir };
        const run = (...options: string[]) => {
          const driver = dir + "/lookup";
          const prefix = sysroot ? ["-L", resolve(sysroot, "usr/aarch64-linux-gnu"), driver] : [];
          execFileSync(sysroot ? "qemu-aarch64" : driver, [...prefix, ...args, ...options], { timeout: 5000, env });
        };
        run();
        if (mode === 1) run("tune");
        if (flat && mode === 1) {
          run("quick");
          run("warning");
        }
        if (flat) run("late");
      }
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  });
}
