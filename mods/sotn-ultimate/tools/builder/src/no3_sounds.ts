// SPDX-License-Identifier: AGPL-3.0-or-later
// mods/sotn-ultimate/tools/gen_no3_sounds.py: NO3's bank with the Saturn's hoofbeat for
// Richter's / Maria's horse ride (SDD2.PCM clip 1, signed 8-bit 22,050 Hz,
// at 11,025 Hz) in SFX_SCIFI_BLAST's slot (0x7D1), with the envelope and
// loudness of the PS1's horse, the Valhalla Knight's gallop (0x719, NO2);
// and Richter's / Maria's NO3 bank (BIN/NO3RIDE.BIN, rideBank): the neigh at
// the gate (clip 2, 22,050 Hz) over Death's two Alucard-only samples;
// and NP3's bank (buildNp3Bank); the Soul Prison's loop cache in NO3's, the
// ride's and NP3's (entranceNo3, buildNp3Bank: node/entrance_cache.ts's)
import { type AudioModule } from "./audio.ts";
import { roundHalfEven, type Dsp } from "./dsp.ts";
import { encodeVag } from "./grunts.ts";
import type { SfxCfg } from "./mar_sounds.ts";
import { addCache, hasCache } from "./stage_sounds.ts";
import { centre, resample, Vab, type Tone } from "./vab.ts";

const NO3 = "ST/NO3/SD_ZKNO3";
const NP3 = "ST/NP3/SD_ZKNP3";
const NO2 = "ST/NO2/SD_ZKNO2";
const CLIP = [0, 0x1AB0];
const RATE = 11025;
const VB_LIMIT = 0x1A610; // the largest retail stage bank (gen_gdn_sounds.py)
const NEIGH = [0x1AC0, 0x7930];
const NEIGH_RATE = 22050;
const NEIGH_ID = "79E";
const NEIGH_OVER = ["7A0", "7A1"];
const SECTOR = 2048;

// what rideBank needs besides the bank: the Saturn's clips, the hoofbeat's
// tone (the Valhalla Knight's) and the sfx config
export interface RideInputs {
    sdd2: Uint8Array;
    gallop: Tone;
    cfg: Record<string, SfxCfg>;
}

export async function rideInputs(ps1: (path: string) => Promise<Uint8Array>, sdd2: Uint8Array,
                                 cfg: Record<string, SfxCfg>): Promise<RideInputs> {
    const sv = new Vab(await ps1(NO2 + ".VH"), await ps1(NO2 + ".VB"));
    const o = cfg["719"];
    return { sdd2, gallop: sv.tones.get(o.prog)![o.tone], cfg };
}

// -> [SD_ZKNO3.VH, SD_ZKNO3.VB, BIN/NO3RIDE.BIN's first part]
export async function buildNo3Bank(a: AudioModule, dsp: Dsp, ps1: (path: string) => Promise<Uint8Array>,
                                   sdd2: Uint8Array, cfg: Record<string, SfxCfg>): Promise<[Uint8Array, Uint8Array, Uint8Array]> {
    const vab = new Vab(await ps1(NO3 + ".VH"), await ps1(NO3 + ".VB"));
    const r = await rideInputs(ps1, sdd2, cfg);
    const o = cfg["719"];
    const e = cfg["7D1"];
    if (!o || !e || o.vabid !== 3 || e.vabid !== 3) {
        throw new Error("no3 sounds: sfx config");
    }
    const slot = vab.tones.get(e.prog)!;
    if (slot[e.tone].vol !== 0 || slot[e.tone + 1].vol !== 0) {
        throw new Error("no3 sounds: the slot is not empty");
    }
    const x = Array.from(sdd2.subarray(CLIP[0], CLIP[1]), (b) => (b >= 128 ? b - 256 : b) * 256);
    vab.vags.push(encodeVag(a, resample(dsp, x, 22050, RATE)[0], RATE));
    const st = r.gallop;
    const [c, f] = centre(dsp, e.note, RATE);
    slot[e.tone] = { ...st, prog: e.prog, vag: vab.vags.length, center: c, shift: f,
                     vol: Math.min(127, roundHalfEven(st.vol * o.volume / e.volume)) };
    const [vh, vb] = vab.write();
    if (vb.length > VB_LIMIT) {
        throw new Error("no3 sounds: NO3's bank too big");
    }
    return [vh, vb, rideBank(a, dsp, vh, vb, r)];
}

// gen_no3_sounds.ride_bank: a part of BIN/NO3RIDE.BIN, NO3's bank vh + vb
// (ours, or the PSP dub's) with the neigh over the two Alucard-only samples,
// then a silent filler as long as the rest; their tones silenced, the neigh's
// tone on it. Its VH in whole sectors, then its VB in whole sectors
export function rideBank(a: AudioModule, dsp: Dsp, vh: Uint8Array, vb: Uint8Array, r: RideInputs): Uint8Array {
    const ride = new Vab(vh, vb);
    const o = r.cfg["719"];
    const vags = NEIGH_OVER.map((i) => ride.tones.get(r.cfg[i].prog)![r.cfg[i].tone].vag);
    const room = ride.vags[vags[0] - 1].length + ride.vags[vags[1] - 1].length;
    const nx = Array.from(r.sdd2.subarray(NEIGH[0], NEIGH[1]), (b) => (b >= 128 ? b - 256 : b) * 256);
    const body = encodeVag(a, nx, NEIGH_RATE);
    if (vags[1] !== vags[0] + 1 || body.length >= room) {
        throw new Error("no3 sounds: the neigh doesn't fit");
    }
    ride.vags[vags[0] - 1] = body;
    ride.vags[vags[1] - 1] = new Uint8Array(room - body.length);
    for (const tones of ride.tones.values()) {
        for (const tn of tones) {
            if (vags.includes(tn.vag)) {
                tn.vol = 0;
            }
        }
    }
    const n = r.cfg[NEIGH_ID];
    const ns = ride.tones.get(n.prog)!;
    if (n.vabid !== 3 || ns[n.tone].vol !== 0 || ns[n.tone + 1].vol !== 0) {
        throw new Error("no3 sounds: the neigh's slot is not empty");
    }
    const st = r.gallop;
    const [cn, fn] = centre(dsp, n.note, NEIGH_RATE);
    ns[n.tone] = { ...st, prog: n.prog, vag: vags[0], center: cn, shift: fn,
                   vol: Math.min(127, roundHalfEven(st.vol * o.volume / n.volume)) };
    const [rvh, rvb] = ride.write();
    if (rvh.length !== vh.length || rvb.length !== vb.length) {
        throw new Error("no3 sounds: the ride's bank changed size");
    }
    const vhLen = Math.ceil(rvh.length / SECTOR) * SECTOR;
    const out = new Uint8Array(vhLen + Math.ceil(rvb.length / SECTOR) * SECTOR);
    out.set(rvh);
    out.set(rvb, vhLen);
    return out;
}

// NP3's bank (ST/NP3/SD_ZKNP3), as node/entrance_cache.ts makes it: the
// retail bank with Saturn Maria's Entrance music's loop cache (the Soul
// Prison's, gen_saturn_music.py's build/us/mod_xa_cache_rprs.wav, or
// src/xa_cache.ts's) in a new program 9 (entranceCached; its programs 0-8 are
// all taken). Only the variants made from it play a cache (src/char_banks.ts:
// the Saturn Maria's and the Saturn Richter's NP3 banks swap it for their
// own); the players its own bank is for (src/st/sel/mod_char_banks.h) never
// hear it. Without a cache: the retail bank, its VB grown to the disc's VB
// length (vbLen: DRA streams the stage table's VB length, and
// SsVabTransBodyPartly fails past the VH's total) by one blank sample nothing
// plays, its VH in vhLen bytes with zeros after it (SsVabOpenHeadSticky reads
// only the programs its header counts). -> [vh, vb]
export const NP3_CACHE_PROG = 9;

export interface Np3Cache {
    wav: Uint8Array;
    template: Tone;
    trackId: number;
}

export async function buildNp3Bank(a: AudioModule, dsp: Dsp, ps1: (path: string) => Promise<Uint8Array>,
                                   cache: Np3Cache | null, vhLen: number, vbLen: number): Promise<[Uint8Array, Uint8Array]> {
    const vh = await ps1(NP3 + ".VH");
    const vb = await ps1(NP3 + ".VB");
    if (cache) {
        const r = entranceCached(a, dsp, vh, vb, cache, "NP3");
        return [r[0], r[1]];
    }
    const dv = new DataView(vh.buffer, vh.byteOffset, vh.byteLength);
    const vs = dv.getUint16(22, true);
    const vt = 32 + 128 * 16 + dv.getUint16(18, true) * 512;
    let total = 0;
    for (let i = 1; i <= vs; i++) {
        total += dv.getUint16(vt + 2 * i, true) << 3;
    }
    const rest = vbLen - total;
    if (total !== vb.length || vh.length > vhLen || rest < 0 || rest % 16 || rest >> 3 > 0xFFFF || vs >= 254) {
        throw new Error("np3 sounds: can't lay the retail bank out in " + vhLen + " + " + vbLen + " bytes");
    }
    const h = new Uint8Array(vhLen);
    h.set(vh);
    if (rest) {
        const hv = new DataView(h.buffer);
        hv.setUint16(22, vs + 1, true);
        hv.setUint16(vt + 2 * (vs + 1), rest >> 3, true);
        hv.setUint32(12, hv.getUint32(12, true) + rest, true); // (the VAB's file size)
    }
    const b = new Uint8Array(vbLen);
    b.set(vb);
    return [h, b];
}

// Saturn Maria's Entrance (NO3 / NP3) plays the Soul Prison's music (SD2C,
// src/dra/5087C.c ModStageMusic): its loop cache in a new program 9 (their
// programs 0-8 are all taken) of a bank (node/entrance_cache.ts, the
// builder's no3_sounds / np3_sounds). -> [vh, vb, the cache's rate]
export function entranceCached(a: AudioModule, dsp: Dsp, vh: Uint8Array, vb: Uint8Array, cache: Np3Cache,
                               what: string): [Uint8Array, Uint8Array, number] {
    if (hasCache(vh)) {
        throw new Error(what + ": already has a cache (rerun its generator first)");
    }
    const r = addCache(a, dsp, new Vab(vh, vb), cache.wav, NP3_CACHE_PROG, cache.template, cache.trackId);
    if (!r) {
        throw new Error(what + ": the loop cache doesn't fit at any rate");
    }
    return r;
}

// that cache in NO3's bank and in the ride's PS1 part (Richter's / Maria's
// NO3 bank: buildNo3Bank's; the PSP dub's part is made from the PSP NO3
// bank, made from NO3's). src/dra/cd.c loads the ride's parts with NO3's
// sizes, in parts of `sectors` (mods/sotn-ultimate/src/disc/cd_mod_files.h
// MOD_NO3RIDE_SECTORS: checked here). -> NO3's VH and VB, the ride part
export function entranceNo3(a: AudioModule, dsp: Dsp, vh: Uint8Array, vb: Uint8Array, ride: Uint8Array,
                            cache: Np3Cache, sectors: number,
                            log?: (what: string, vb: number, rate: number) => void):
        { vh: Uint8Array; vb: Uint8Array; ride: Uint8Array } {
    const vhs = Math.ceil(vh.length / SECTOR) * SECTOR;
    const part = ride.subarray(0, vhs + Math.ceil(vb.length / SECTOR) * SECTOR);
    const [nvh, nvb, nr] = entranceCached(a, dsp, vh, vb, cache, "NO3");
    log?.("NO3", nvb.length, nr);
    const [rvh, rvb, rr] = entranceCached(a, dsp, part.slice(0, vh.length), part.slice(vhs, vhs + vb.length), cache,
                                          "NO3 ride");
    log?.("NO3 ride", rvb.length, rr);
    if (rvh.length !== nvh.length || rvb.length !== nvb.length) {
        throw new Error("NO3 ride: not NO3's size");
    }
    const rvhs = Math.ceil(rvh.length / SECTOR) * SECTOR;
    const out = new Uint8Array(rvhs + Math.ceil(rvb.length / SECTOR) * SECTOR);
    out.set(rvh);
    out.set(rvb, rvhs);
    if (out.length !== sectors * SECTOR) {
        throw new Error("NO3RIDE.BIN's part is " + out.length / SECTOR + " sectors: set MOD_NO3RIDE_SECTORS "
                        + "(cd_mod_files.h) and make_hollow.ts to it");
    }
    return { vh: nvh, vb: nvb, ride: out };
}
