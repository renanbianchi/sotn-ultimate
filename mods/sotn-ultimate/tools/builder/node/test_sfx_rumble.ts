// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_sfx_rumble.ts [DISC.bin]
// src/sfx_rumble.ts against gen_sfx_rumble.py: the same settings (its
// --config), the same files (build/us, else disks/us, as the Python reads
// them; with DISC.bin, that built image's files, as the builder reads them)
// -> the same arrays as the build's build/us/mod/resident/rumble_sfx.h
import * as fs from "node:fs";
import * as path from "node:path";
import { execFileSync } from "node:child_process";
import { IsoFs } from "../src/disc.ts";
import { md5 } from "../src/md5.ts";
import { buildSfxRumble, type RumbleConfig } from "../src/sfx_rumble.ts";
import { parseCArrays } from "./c_arrays.ts";
import { fileSource, ROOT } from "./util.ts";

const HDR = path.join(ROOT, "build/us/mod/resident/rumble_sfx.h");
const cfg: RumbleConfig = JSON.parse(execFileSync(path.join(ROOT, ".venv/bin/python"),
    [path.join(ROOT, "mods/sotn-ultimate/tools/gen_sfx_rumble.py"), "--config"], { cwd: ROOT, encoding: "utf8" }));
const disc = process.argv[2];
let read: (p: string) => Promise<Uint8Array>;
if (disc) {
    const iso = await IsoFs.open(fileSource(disc));
    read = (p) => iso.readFile(p);
} else {
    read = async (p) => {
        const b = path.join(ROOT, "build/us", path.basename(p));
        return new Uint8Array(fs.readFileSync(fs.existsSync(b) ? b : path.join(ROOT, "disks/us", p)));
    };
}
const t0 = performance.now();
const { arrays } = await buildSfxRumble(cfg, read);
const ref = new Map(parseCArrays(HDR).map((a) => [a.name, a]));
let ok = ref.size === arrays.size;
for (const [name, a] of arrays) {
    const r = ref.get(name);
    const same = !!r && r.size === a.size && r.values.length === a.values.length &&
        r.values.every((v, i) => v === a.values[i]);
    ok &&= same;
    console.log("%s: %d values, ts %s, python %s%s", name, a.values.length, md5(new Uint8Array(a.values)),
                r ? md5(new Uint8Array(r.values)) : "-", same ? " IDENTICAL" : " DIFFER");
}
console.log("sfx_rumble (%s): %s (%s s)", disc ? "disc image" : "build files", ok ? "IDENTICAL" : "DIFFER",
            ((performance.now() - t0) / 1000).toFixed(1));
process.exit(ok ? 0 : 1);
