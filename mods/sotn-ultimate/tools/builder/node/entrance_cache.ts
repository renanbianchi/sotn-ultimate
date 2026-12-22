// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/entrance_cache.ts
// Saturn Maria's Entrance (NO3 / NP3) plays the Soul Prison's music (SD2C,
// src/dra/5087C.c ModStageMusic): its loop cache (gen_saturn_music.py's
// build/us/mod_xa_cache_rprs.wav) in a new program 9 (src/no3_sounds.ts
// entranceCached; their programs 0-8 are all taken) of
//   - NO3's bank, build/us/SD_ZKNO3 (gen_no3_sounds.py's, in place),
//   - Richter's / Maria's NO3 bank, BIN/NO3RIDE.BIN's first part
//     (build/us/NO3RIDE.BIN, gen_no3_sounds.py's, in place; its PSP part,
//     gen_psp_sfx.py's, is made from the PSP NO3 bank, made from this one),
//   - NP3's, build/us/SD_ZKNP3 (from the disc's; `make disk` takes it over).
// The PSP / JP dub banks are made from these (gen_psp_sfx.py MODDED), the
// cache with them. Runs after gen_no3_sounds.py, before gen_psp_sfx.py.
// src/dra/cd.c loads NO3RIDE.BIN's parts with NO3's sizes:
// mods/sotn-ultimate/src/disc/cd_mod_files.h MOD_NO3RIDE_SECTORS must be a
// part's sectors (checked by src/no3_sounds.ts entranceNo3). The release
// builder does the same in its no3_sounds / np3_sounds converters.
import * as fs from "node:fs";
import * as path from "node:path";
import { Dsp } from "../src/dsp.ts";
import { entranceCached, entranceNo3 } from "../src/no3_sounds.ts";
import { cacheTemplate } from "../src/stage_sounds.ts";
import { audioModule } from "./audio_cli.ts";
import { ROOT, xaCacheId } from "./util.ts";

const B = (p: string): string => path.join(ROOT, p);
const rd = (p: string): Uint8Array => new Uint8Array(fs.readFileSync(B(p)));
const log = (what: string, vb: number, rate: number): void =>
    console.log("entrance cache: %s, bank %d bytes, loop cache at %d Hz", what, vb, rate);

const a = await audioModule();
const dsp = new Dsp(a as never);
const cache = { wav: rd("build/us/mod_xa_cache_rprs.wav"), template: await cacheTemplate(async (p) => rd("disks/us/" + p)),
                trackId: xaCacheId("rprs") };
const hdr = fs.readFileSync(B("mods/sotn-ultimate/src/disc/cd_mod_files.h"), "utf8");
const sectors = Number(/#define MOD_NO3RIDE_SECTORS (\d+)/.exec(hdr)![1]);

// NO3, and the ride bank's first part
const n = entranceNo3(a, dsp, rd("build/us/SD_ZKNO3.VH"), rd("build/us/SD_ZKNO3.VB"), rd("build/us/NO3RIDE.BIN"),
                      cache, sectors, log);
fs.writeFileSync(B("build/us/SD_ZKNO3.VH"), n.vh);
fs.writeFileSync(B("build/us/SD_ZKNO3.VB"), n.vb);
// (the PSP part: gen_psp_sfx.py appends it; a second copy of the first until then)
fs.writeFileSync(B("build/us/NO3RIDE.BIN"), new Uint8Array([...n.ride, ...n.ride]));

// NP3, from the disc's
const [pvh, pvb, pr] = entranceCached(a, dsp, rd("disks/us/ST/NP3/SD_ZKNP3.VH"), rd("disks/us/ST/NP3/SD_ZKNP3.VB"),
                                      cache, "NP3");
log("NP3", pvb.length, pr);
fs.writeFileSync(B("build/us/SD_ZKNP3.VH"), pvh);
fs.writeFileSync(B("build/us/SD_ZKNP3.VB"), pvb);
