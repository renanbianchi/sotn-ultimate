// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_cen.ts
// src/cen_sounds.ts against the build's gen_cen_sounds.py output
// (build/us/SD_ZKCEN.VH/.VB, CEN_SD_PS1.bin), same inputs from disks/, with
// the Saturn Maria fight's loop cache as the build adds it
// (src/stage_sounds.ts cenPadded; build/us/mod_xa_cache_cen.wav)
import * as fs from "node:fs";
import * as path from "node:path";
import { buildCen, CEN_CACHE, cenCfgIds } from "../src/cen_sounds.ts";
import { Dsp } from "../src/dsp.ts";
import { md5 } from "../src/md5.ts";
import { cacheTemplate, cenPadded } from "../src/stage_sounds.ts";
import { audioModule } from "./audio_cli.ts";
import { ROOT, sfxConfig, xaCacheId } from "./util.ts";

const rd = (d: string) => async (p: string): Promise<Uint8Array> => new Uint8Array(fs.readFileSync(path.join(ROOT, d, p)));
const t0 = performance.now();
const dsp = new Dsp((await audioModule()) as never);
const r = await buildCen(audioModule, dsp, { readFile: rd("disks/saturn") }, rd("disks/us"), sfxConfig(cenCfgIds()));
const c = cenPadded(await audioModule(), dsp, r.ps1, {
    wav: await rd("build/us")("mod_xa_cache_" + CEN_CACHE.key + ".wav"), template: await cacheTemplate(rd("disks/us")),
    trackId: xaCacheId(CEN_CACHE.key), maxRate: CEN_CACHE.maxRate, adsr2: CEN_CACHE.adsr2,
        dead: CEN_CACHE.dead });
console.log("rate cap %d, loop cache at %d Hz, %s s", r.cap, c.rate, ((performance.now() - t0) / 1000).toFixed(1));
for (const [name, mine] of [["SD_ZKCEN.VH", c.vh], ["SD_ZKCEN.VB", c.vb], ["CEN_SD_PS1.bin", c.data]] as const) {
    const ref = await rd("build/us")(name);
    console.log("%s: ts %s, python %s%s", name, md5(mine), md5(ref), md5(mine) === md5(ref) ? " IDENTICAL" : " DIFFER");
}
