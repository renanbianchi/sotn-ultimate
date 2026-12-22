// SPDX-License-Identifier: AGPL-3.0-or-later
// The character sound banks (mods/sotn-ultimate/docs/sound_banks.md): a
// stage's bank per character / version. Each VARIANTS bank (PS1 and PSP dub)
// is its source with its loop cache swapped; they follow the ride's two parts
// in BIN/NO3RIDE.BIN. The build runs this through
// mods/sotn-ultimate/tools/builder/node/char_banks.ts (which also writes the
// table, src/st/sel/mod_char_banks.h), the builder through its char_banks
// converter (src/build.ts).
import type { AudioModule } from "./audio.ts";
import type { Dsp } from "./dsp.ts";
import { replaceCache } from "./stage_sounds.ts";
import type { Tone } from "./vab.ts";

const SECTOR = 2048;

// The variants: a stage's bank for some players (MOD_WHO_* names), made from
// a source bank (its PS1 and PSP-dub versions) with another track's cache.
// Their parts follow the ride's (0, 1) in this order (stage by stage, as
// CHAR_STAGES).
export interface Variant {
    what: string;
    stage: "NO3" | "NP3";
    who: string[];
    source: "ride" | "np3";
    cache: string; // gen_saturn_music.py CACHE key
    // its cache's rate: the highest that fits at or under this, the same in
    // every bank of the variant's player (both dubs, every stage: no change
    // of sound between them)
    cacheRate?: number;
}
export const VARIANTS: Variant[] = [
    { what: "NO3 for the Saturn Richter: the ride's neigh, his Entrance music's cache (SD2A)",
      stage: "NO3", who: ["RICHTER_SAT"], source: "ride", cache: "ricent", cacheRate: 33000 },
    { what: "NP3 for the Saturn Richter: his Entrance music's cache (SD2A)",
      stage: "NP3", who: ["RICHTER_SAT"], source: "np3", cache: "ricent", cacheRate: 33000 },
    { what: "NP3 for the Saturn Maria: her Entrance music's cache (the Soul Prison's, SD2C) at her NO3 one's rate",
      stage: "NP3", who: ["MARIA_SAT"], source: "np3", cache: "rprs", cacheRate: 30000 },
];
export const CHAR_STAGES = ["NO3", "NP3"];

// a bank whose samples total less than the stage's VB length gets a blank
// sample (nothing plays it) for the rest: DRA streams the stage's VB length
// (src/dra/cd.c) and SsVabTransBodyPartly fails past the VH's total (the
// load then retries forever). gen_psp_sfx.py pads its dub banks the same way
export function fillBody(vh: Uint8Array, vb: Uint8Array, vbLen: number, what: string): [Uint8Array, Uint8Array] {
    const dv = new DataView(vh.buffer, vh.byteOffset, vh.byteLength);
    const vs = dv.getUint16(22, true);
    let progs = 0;
    for (let i = 0; i < 128; i++) {
        progs += vh[32 + i * 16] ? 1 : 0;
    }
    const vt = 32 + 128 * 16 + progs * 512;
    let total = 0;
    for (let i = 1; i <= vs; i++) {
        total += dv.getUint16(vt + 2 * i, true) << 3;
    }
    if (total !== vb.length) {
        throw new Error(what + ": its VB isn't its samples' total");
    }
    const rest = vbLen - total;
    if (rest === 0) {
        return [vh, vb];
    }
    if (rest < 0 || rest % 16 || rest >> 3 > 0xFFFF || vs >= 254) {
        throw new Error(what + ": can't pad its VB to the stage's (" + rest + " bytes)");
    }
    const h = vh.slice();
    const hv = new DataView(h.buffer);
    hv.setUint16(22, vs + 1, true);
    hv.setUint16(vt + 2 * (vs + 1), rest >> 3, true);
    hv.setUint32(12, hv.getUint32(12, true) + rest, true); // (the VAB's file size)
    const b = new Uint8Array(vbLen);
    b.set(vb);
    return [h, b];
}

// a part: VH in whole sectors, then VB padded to the source's length (DRA
// loads the stage's VB length) and the part's (sectors of MOD_NO3RIDE_SECTORS)
function part(vh: Uint8Array, vb: Uint8Array, vbLen: number, sectors: number, what: string): Uint8Array {
    if (vb.length > vbLen) {
        throw new Error(what + ": its VB is longer than the stage's");
    }
    const out = new Uint8Array(sectors * SECTOR);
    const vhs = Math.ceil(vh.length / SECTOR) * SECTOR;
    if (vhs + vbLen > out.length) {
        throw new Error(what + ": more than MOD_NO3RIDE_SECTORS (" + sectors + ")");
    }
    out.set(vh);
    out.set(vb, vhs);
    return out;
}

export interface CharBankInputs {
    ride: Uint8Array; // BIN/NO3RIDE.BIN's ride parts (0: PS1, 1: PSP dub), or more
    no3: [number, number]; // NO3's bank VH and VB lengths (the ride parts' layout)
    np3Ps1: [Uint8Array, Uint8Array]; // NP3's bank (with the Soul Prison cache)
    np3Psp: () => [Uint8Array, Uint8Array]; // its PSP-dub version (read again for each variant)
    sectors: number; // MOD_NO3RIDE_SECTORS
    template: Tone; // the cache tones' template (stage_sounds.ts cacheTemplate)
    cache: (key: string) => Promise<{ wav: Uint8Array; trackId: number }>;
    log?: (v: Variant, psp: boolean, rate: number) => void;
}

// -> the variants' parts back to back (BIN/NO3RIDE.BIN from part 2 on)
export async function buildCharBanks(a: AudioModule, dsp: Dsp, inp: CharBankInputs): Promise<Uint8Array> {
    const [no3vh, no3vb] = inp.no3;
    const ridePart = (k: number): [Uint8Array, Uint8Array] => {
        const o = k * inp.sectors * SECTOR;
        const vhs = Math.ceil(no3vh / SECTOR) * SECTOR;
        return [inp.ride.slice(o, o + no3vh), inp.ride.slice(o + vhs, o + vhs + no3vb)];
    };
    const parts: Uint8Array[] = [];
    for (const st of CHAR_STAGES) {
        for (const v of VARIANTS.filter((x) => x.stage === st)) {
            const { wav, trackId } = await inp.cache(v.cache);
            const sources = v.source === "ride" ? [ridePart(0), ridePart(1)] : [inp.np3Ps1, inp.np3Psp()];
            sources.forEach(([vh, vb], i) => {
                const r = replaceCache(a, dsp, vh, vb, wav, inp.template, trackId, undefined, v.cacheRate);
                if (!r) {
                    throw new Error(v.what + ": the cache doesn't fit");
                }
                inp.log?.(v, i > 0, r[2]);
                const [fh, fb] = fillBody(r[0], r[1], vb.length, v.what);
                parts.push(part(fh, fb, vb.length, inp.sectors, v.what));
            });
        }
    }
    const out = new Uint8Array(parts.reduce((s, p) => s + p.length, 0));
    let o = 0;
    for (const p of parts) {
        out.set(p, o);
        o += p.length;
    }
    return out;
}

// a PSP-dub bank in BIN/SFX_PSP.BIN at sector name - 1 (DRA's Lba.name, as
// src/dra/mod_psp_sfx.h MOD_PSP_SFX_<STAGE>; 0: none, the PS1 bank instead),
// laid out as the PS1 bank ps1 (VH in whole sectors, then VB)
export function pspBank(sfxPsp: Uint8Array, name: number, ps1: [Uint8Array, Uint8Array]): [Uint8Array, Uint8Array] {
    if (!name) {
        return ps1;
    }
    const o = (name - 1) * SECTOR;
    const vhs = Math.ceil(ps1[0].length / SECTOR) * SECTOR;
    return [sfxPsp.slice(o, o + ps1[0].length), sfxPsp.slice(o + vhs, o + vhs + ps1[1].length)];
}
