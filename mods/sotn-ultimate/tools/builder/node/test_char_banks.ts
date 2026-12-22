// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_char_banks.ts DISC.bin [SATURN_TRACK1.bin]
// The builder's char_banks converter (src/char_banks.ts) against the build's
// character banks: from DISC's own banks (BIN/NO3RIDE.BIN's ride parts,
// ST/NP3/SD_ZKNP3, BIN/SFX_PSP.BIN's PSP NP3 bank) and the loop caches as the
// builder cuts them (src/xa_cache.ts, from the Saturn disc's image when
// given, else disks/saturn), the variant parts must be identical to DISC's
// BIN/NO3RIDE.BIN from part 2 on and to build/us/NO3RIDE.BIN's
// (node/char_banks.ts).
import * as fs from "node:fs";
import * as path from "node:path";
import { buildCharBanks, pspBank } from "../src/char_banks.ts";
import { IsoFs } from "../src/disc.ts";
import { Dsp } from "../src/dsp.ts";
import { md5 } from "../src/md5.ts";
import { cacheTemplate } from "../src/stage_sounds.ts";
import { cacheOf } from "../src/xa_cache.ts";
import { audioModule } from "./audio_cli.ts";
import { charBanksConfig, musicConfig } from "./make_hollow.ts";
import { fileSource, ROOT } from "./util.ts";

const SECTOR = 2048;
if (!process.argv[2]) {
    throw new Error("usage: test_char_banks.ts DISC.bin [SATURN_TRACK1.bin]");
}
const disc = await IsoFs.open(fileSource(process.argv[2]));
const saturn = process.argv[3] ? await IsoFs.open(fileSource(process.argv[3]))
    : { readFile: async (p: string): Promise<Uint8Array> => new Uint8Array(fs.readFileSync(path.join(ROOT, "disks/saturn", p))) };
const cfg = charBanksConfig();
const caches = { saturn, audio: audioModule, music: musicConfig() };
const ride = await disc.readFile("BIN/NO3RIDE.BIN");
const np3Ps1: [Uint8Array, Uint8Array] = [await disc.readFile("ST/NP3/SD_ZKNP3.VH"), await disc.readFile("ST/NP3/SD_ZKNP3.VB")];
const sfxPsp = await disc.readFile("BIN/SFX_PSP.BIN");
const a = await audioModule();
const t0 = performance.now();
const mine = await buildCharBanks(a, new Dsp(a as never), {
    ride,
    no3: [(await disc.lookup("ST/NO3/SD_ZKNO3.VH")).size, (await disc.lookup("ST/NO3/SD_ZKNO3.VB")).size],
    np3Ps1,
    np3Psp: () => pspBank(sfxPsp, cfg.np3Psp, np3Ps1),
    sectors: cfg.sectors,
    template: await cacheTemplate(async (p) => new Uint8Array(fs.readFileSync(path.join(ROOT, "disks/us", p)))),
    cache: (key) => cacheOf(caches, key),
    log: (v, psp, rate) => console.log("%s (%s): loop cache at %d Hz", v.what, psp ? "PSP" : "PS1", rate),
});
console.log("made in %s s", ((performance.now() - t0) / 1000).toFixed(1));
let bad = 0;
const at = 2 * cfg.sectors * SECTOR;
const build = new Uint8Array(fs.readFileSync(path.join(ROOT, "build/us/NO3RIDE.BIN")));
for (const [what, ref] of [[process.argv[2], ride], ["build/us/NO3RIDE.BIN", build]] as const) {
    // (a file's last sector is padded on the disc)
    const want = ref.subarray(at, at + mine.length);
    const ok = md5(want) === md5(mine) && ref.subarray(at + mine.length).every((x) => x === 0);
    bad += ok ? 0 : 1;
    console.log("%s from part 2: %d parts, %s", what, mine.length / (cfg.sectors * SECTOR), ok ? "IDENTICAL" : "DIFFERS");
}
console.log(bad ? "FAIL" : "OK: the character banks as the build's");
process.exit(bad ? 1 : 0);
