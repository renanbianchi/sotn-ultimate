// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_np3_bank.ts [DISC.bin]
// src/no3_sounds.ts buildNp3Bank against node/entrance_cache.ts's NP3 bank
// (build/us/SD_ZKNP3.VH/.VB, or DISC's ST/NP3/SD_ZKNP3 when given):
// - with the build's loop-cache WAV (build/us/mod_xa_cache_rprs.wav): must
//   be identical;
// - without it (buildNp3Bank's no-cache layout; the release builder now
//   passes the cache, src/xa_cache.ts): which bytes differ (the cache's tones in the VH, the cache audio at the
//   end of the VB) and that none of the cache's audio is in it.
// Inputs from disks/us.
import * as fs from "node:fs";
import * as path from "node:path";
import { IsoFs } from "../src/disc.ts";
import { Dsp } from "../src/dsp.ts";
import { md5 } from "../src/md5.ts";
import { buildNp3Bank } from "../src/no3_sounds.ts";
import { cacheTemplate } from "../src/stage_sounds.ts";
import { audioModule } from "./audio_cli.ts";
import { fileSource, ROOT, xaCacheId } from "./util.ts";

const rd = (d: string) => async (p: string): Promise<Uint8Array> => new Uint8Array(fs.readFileSync(path.join(ROOT, d, p)));
const disc = process.argv[2] ? await IsoFs.open(fileSource(process.argv[2])) : null;
const ref = async (ext: string): Promise<Uint8Array> =>
    disc ? disc.readFile("ST/NP3/SD_ZKNP3" + ext) : rd("build/us")("SD_ZKNP3" + ext);
const where = disc ? process.argv[2] : "build/us/SD_ZKNP3";
const [rvh, rvb] = [await ref(".VH"), await ref(".VB")];
const a = await audioModule();
const dsp = new Dsp(a as never);
let bad = 0;

const cache = { wav: await rd("build/us")("mod_xa_cache_rprs.wav"), template: await cacheTemplate(rd("disks/us")),
                trackId: xaCacheId("rprs") };
const [vh, vb] = await buildNp3Bank(a, dsp, rd("disks/us"), cache, rvh.length, rvb.length);
for (const [ext, mine, want] of [[".VH", vh, rvh], [".VB", vb, rvb]] as const) {
    const ok = md5(mine) === md5(want);
    bad += ok ? 0 : 1;
    console.log("with the cache WAV: %s: %d bytes, %s", ext, mine.length, ok ? "IDENTICAL to " + where : "DIFFERS");
}

// without it
const [nvh, nvb] = await buildNp3Bank(a, dsp, rd("disks/us"), null, rvh.length, rvb.length);
const retailVb = (await rd("disks/us")("ST/NP3/SD_ZKNP3.VB")).length;
const diffs = (x: Uint8Array, y: Uint8Array): number[] => {
    const out: number[] = [];
    for (let i = 0; i < Math.max(x.length, y.length); i++) {
        if (x[i] !== y[i]) {
            out.push(i);
        }
    }
    return out;
};
const dh = diffs(nvh, rvh);
const db = diffs(nvb, rvb);
const sizesOk = nvh.length === rvh.length && nvb.length === rvb.length;
const headOk = db.every((i) => i >= retailVb);
const tailBlank = nvb.subarray(retailVb).every((x) => x === 0);
console.log("without the cache WAV: sizes %s (VH %d, VB %d)", sizesOk ? "as " + where : "DIFFER", nvh.length, nvb.length);
console.log("  VH: %d bytes differ (0x%s-0x%s: the header's sample count / file size / marker / track id, "
            + "program 9's record and tones, the sample sizes)", dh.length, dh[0]?.toString(16), dh.at(-1)?.toString(16));
console.log("  VB: bytes 0-%d (the retail samples) %s; bytes %d-%d (%d bytes): %d differ, the cache audio in %s, "
            + "%s here", retailVb - 1, headOk ? "identical" : "DIFFER", retailVb, nvb.length - 1, nvb.length - retailVb,
            db.length, where, tailBlank ? "zeros (a blank sample)" : "NOT BLANK");
bad += sizesOk && headOk && tailBlank ? 0 : 1;
console.log(bad ? bad + " FAILED" : "all ok");
process.exit(bad ? 1 : 0);
