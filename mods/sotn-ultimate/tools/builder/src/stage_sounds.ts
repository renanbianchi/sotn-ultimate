// SPDX-License-Identifier: AGPL-3.0-or-later
// The Saturn-only stages' sound banks (mods/sotn-ultimate/tools/gen_gdn_sounds.py's build,
// with gen_prs / gen_rgdn / gen_rprs_sounds.py's tables, ported; their
// docstrings have the story): the Saturn stage bank's sounds, rendered by
// src/saturn_sfx.ts, in a PS1 VAB of their own (the unused TE1-TE4 stages'
// bank slots), plus PS1 tones copied where the Saturn's sound is the PS1's
// recording; sample rates capped lower until the bank fits VB_LIMIT. The
// release build runs this (mods/sotn-ultimate/tools/builder/node/stage_sounds.ts).
import { makeWav, satxa, type AudioModule } from "./audio.ts";
import type { IsoFs } from "./disc.ts";
import { roundHalfEven, type Dsp } from "./dsp.ts";
import { renderToPcm } from "./cen_sounds.ts";
import type { SfxCfg } from "./mar_sounds.ts";
import { SfxContext } from "./saturn_sfx.ts";
import { centre, decodeVag, resample, Vab, type Tone } from "./vab.ts";

type Files = Pick<IsoFs, "readFile">;

const VB_LIMIT = 0x1A610; // the largest retail stage bank (DRE)

// The SPU's 4-point Gaussian interpolation, as a Gaussian of this many source
// samples (its phase-0 weights, ~0.15 / 0.70 / 0.15): a low-pass the CD input
// doesn't go through, so the loop cache came out duller than the XA around it
// (about a fifth of its energy above 10 kHz, recorded 2026-11-26). The cache
// is pre-emphasised by its inverse (capped at EMPH_MAX, eased back to flat
// near Nyquist): flat to ~0.75 of its Nyquist after the SPU.
const SPU_GAUSS_SIGMA = 0.568;
const EMPH_TAPS = 31;
const EMPH_MAX = 4;

function emphasis(x: ArrayLike<number>): Float64Array {
    const h = (EMPH_TAPS - 1) / 2, n = 512;
    const tap = new Float64Array(EMPH_TAPS);
    for (let j = -h; j <= h; j++) {
        let s = 0;
        for (let k = 0; k <= n; k++) {
            const w = Math.PI * k / n;
            let g = Math.min(EMPH_MAX, Math.exp(SPU_GAUSS_SIGMA ** 2 * w * w / 2));
            if (w > 0.85 * Math.PI) {
                g = 1 + (g - 1) * (0.5 + 0.5 * Math.cos(Math.PI * (w - 0.85 * Math.PI) / (0.15 * Math.PI)));
            }
            s += (k === 0 || k === n ? 0.5 : 1) * g * Math.cos(w * j);
        }
        tap[j + h] = s / n * (0.5 + 0.5 * Math.cos(Math.PI * j / (h + 1)));
    }
    const dc = tap.reduce((a, b) => a + b, 0);
    const y = new Float64Array(x.length);
    for (let i = 0; i < x.length; i++) {
        let s = 0;
        for (let j = -h; j <= h; j++) {
            const t = i + j;
            if (t >= 0 && t < x.length) {
                s += x[t] * tap[j + h];
            }
        }
        y[i] = Math.max(-32768, Math.min(32767, s / dc));
    }
    return y;
}
const RATE_CAPS = [44100, 32000, 22050, ...Array.from({ length: 19 }, (_, i) => 20000 - 500 * i)];
const TEMPLATE = "ST/NP3/SD_ZKNP3"; // the layout template

export interface StageBank {
    key: string; // gdn, prs, rgdn, rprs
    out: string; // the bank on the disc (no extension)
    header: string; // src/st/<key>/mod_<key>_sfx.h
    description: string;
    stage: string; // the Saturn stage bank
    uncapped: string[]; // kept at the Saturn's rate
    sounds: [string, number, number][]; // (name, Saturn id, PS1 id whose slot it fills)
    ps1Tones: [string, number, number, number][]; // (VAB, program, tone, rate divisor) into the same slot
    ps1Pairs: boolean; // also the tone's pair voice
    cache?: boolean; // the music's loop cache (src/audio/xa_loop.c): program CACHE_PROG
    cacheAdsr2?: number; // its tones' ADSR2 (release) when not CACHE_ADSR2
    rateCap?: Record<string, number>; // a sound's own rate cap (room for the cache)
    boost?: Record<string, number>; // and its level (a lower rate loses its treble's energy)
    // the cache at this rate first: the sounds' rate cap is the highest at
    // which the bank still holds it (else the sounds take the highest cap
    // under VB_LIMIT and the cache what is left above it)
    cacheRate?: number;
}

// The loop cache: the stage music's loop start, played from the bank while the
// drive seeks back (gen_saturn_music.py CACHE writes it: 44100 Hz stereo,
// the track's gain). Its two tones (left, right) go in program CACHE_PROG,
// unused by every stage bank, after the size check: the bank then runs past
// VB_LIMIT into the reverb's work area, which the resident module switches
// off in these stages (their reverb depth is 0, so nothing is heard of it).
// Its rate: the highest of CACHE_RATES (the XA's down to 8 semitones below
// 44100) at which the bank still ends before CACHE_TOP, the work area of the
// reverb's type 0 (0x7FFF0), from the stage bank's slot (DRA g_VabAddrs[3],
// 0x60A40). Keyed on at CACHE_NOTE (the tones' centre follows the rate).
export const CACHE_PROG = 8;
export const CACHE_NOTE = 60;
// the cache tones' ADSR2: sustain held, exponential release at rate 10 (~40
// ms: the fade into the XA when the module keys it off). (A crossfade, a
// linear attack and release with the CD's volume ramped, was tried on
// 2026-11-29 and heard worse: the cache's start lands on one frame or the
// next, ~0 or ~13 ms off, and two copies that far apart crossfaded comb)
export const CACHE_ADSR1 = 0x80FF;
export const CACHE_ADSR2 = 0x5FEA;
const CACHE_RATES = [37800, 33000, 30000, Math.round(44100 * Math.pow(2, -8 / 12))];
export const CACHE_TOP = 0x7FFF0 - 0x60A40;
// a cached bank's header marker (VabHdr reserved1, +0x1C; libsnd ignores it):
// the resident module keeps the reverb off while such a bank is loaded
const CACHE_MARK = [0x58, 0x41, 0x43, 0x31]; // "XAC1"

// a WAV's sample rate (its fmt chunk)
function wavRate(w: Uint8Array): number {
    const v = new DataView(w.buffer, w.byteOffset, w.byteLength);
    let o = 12;
    while (o + 8 <= w.length) {
        const n = v.getUint32(o + 4, true);
        if (String.fromCharCode(w[o], w[o + 1], w[o + 2], w[o + 3]) === "fmt ") {
            return v.getUint32(o + 12, true);
        }
        o += 8 + n + (n & 1);
    }
    throw new Error("WAV: no fmt chunk");
}

// a 16-bit stereo WAV's two channels
function wavStereo(w: Uint8Array): [number[], number[]] {
    const v = new DataView(w.buffer, w.byteOffset, w.byteLength);
    let o = 12;
    while (o + 8 <= w.length) {
        const id = String.fromCharCode(w[o], w[o + 1], w[o + 2], w[o + 3]);
        const n = v.getUint32(o + 4, true);
        if (id === "data") {
            const l: number[] = [];
            const r: number[] = [];
            for (let i = o + 8; i + 3 < o + 8 + n; i += 4) {
                l.push(v.getInt16(i, true));
                r.push(v.getInt16(i + 2, true));
            }
            return [l, r];
        }
        o += 8 + n + (n & 1);
    }
    throw new Error("cache WAV: no data");
}

const NO4 = "ST/NO4/SD_ZKNO4";
const RNO3 = "ST/RNO3/SD_ZRNO3";
const RNZ1 = "ST/RNZ1/SD_ZRNZ1";
const RNO2 = "ST/RNO2/SD_ZRNO2";
export const STAGE_BANKS: StageBank[] = [
    {
        key: "gdn", out: "ST/TE1/SD_ZKTE1", header: "mods/sotn-ultimate/src/garden/gdn/mod_gdn_sfx.h",
        description: "the Garden's own sounds (its stage bank, build/us/SD_ZKTE1)", stage: "SD_TEI.CRT",
        uncapped: ["GARDENER_SHEARS"],
        // (the boss's two sounds and the reward jingle's instrument are the
        // boss stage's, "slb")
        sounds: [
            ["TREE_FACE_FALL", 0x8FA, 0x709],
            ["TREE_FACE_BURST", 0x8FB, 0x70A], ["TREE_HURT", 0x8FC, 0x713], ["TREE_DEATH", 0x8FD, 0x731],
            ["GARGOYLE_CLAW", 0x8FE, 0x725], ["GARGOYLE_DEBRIS", 0x8FF, 0x728], ["MANEATER_BURST", 0x90B, 0x734],
            ["MANEATER_OPEN", 0x90C, 0x726], ["MANEATER_SNAP", 0x90D, 0x733], ["GARDENER_DEATH", 0x90E, 0x735],
            ["GARDENER_SHEARS", 0x90F, 0x73B], ["LEAPER_DEATH", 0x911, 0x751], ["LEAPER_LEAP", 0x912, 0x74B],
            ["LEAPER_FALL", 0x913, 0x74C], ["WATER_SPLASH", 0x777, 0x7C2], ["WATER_SURFACE", 0x778, 0x7C3],
        ],
        ps1Tones: [], ps1Pairs: false, cache: true,
        // the room the boss's sounds left goes to the music's loop cache
        // first, at the XA's rate (it was 27781 Hz with them, the sounds at
        // 12500): the sounds then take the rest (2026-11-29)
        cacheRate: 37800,
    },
    {
        // the Skeleton Leader's boss stage (the Garden's room 2, TE5's slot)
        key: "slb", out: "ST/TE5/SD_ZKTE5", header: "mods/sotn-ultimate/src/garden/slb/mod_slb_sfx.h",
        description: "the boss stage's own sounds (its stage bank, build/us/SD_ZKTE5)", stage: "SD_TEI.CRT",
        uncapped: [],
        sounds: [["BOSS_BOMB", 0x8F7, 0x70B], ["BOSS_DEATH", 0x8F8, 0x72D]],
        // SFX_BOSS_DEFEATED's notes 69..64 (program 1, tone 14): the Saturn's
        // jingle instrument (SD_TEI v00) is this sample, 6 semitones up; at
        // half rate (the centre note an octave up), as in the Garden's bank
        ps1Tones: [["ST/WRP/SD_ZKWRP", 1, 14, 2]], ps1Pairs: false,
        cache: true, // his theme's loop (SD2B, gen_saturn_music.py CACHE)
    },
    {
        key: "prs", out: "ST/TE2/SD_ZKTE2", header: "mods/sotn-ultimate/src/prison/prs/mod_prs_sfx.h",
        description: "the Prison's own sounds (its stage bank, build/us/SD_ZKTE2)", stage: "SD_ROUG.CRT",
        uncapped: [],
        sounds: [
            ["GARGOYLE_CLAW", 0x8FE, 0x725], ["GARGOYLE_DEBRIS", 0x8FF, 0x728], ["SPECTER_A", 0x900, 0x709],
            ["SPECTER_B", 0x901, 0x70A], ["WISP", 0x903, 0x70B],
        ],
        ps1Tones: [[NO4, 6, 10, 1], [NO4, 6, 12, 1], [NO4, 6, 14, 1]], ps1Pairs: true,
        cache: true, // the Cursed Prison's loop (gen_saturn_music.py JUMP)
        // its release at rate 8 (~10 ms): at 10 the cache and the XA, in step,
        // played together long enough to bump the level (x1.5, recorded
        // 2026-11-26)
        cacheAdsr2: 0x5FE8,
    },
    {
        key: "rgdn", out: "ST/TE3/SD_ZKTE3", header: "mods/sotn-ultimate/src/garden/rgdn/mod_rgdn_sfx.h",
        description: "the Hell Garden's own sounds (its stage bank, build/us/SD_ZKTE3)", stage: "SD_TEIX.CRT",
        uncapped: [],
        sounds: [
            ["COPPER_ARMOR_DEATH", 0x8F0, 0x72D], ["IFRIT_DEATH", 0x8F2, 0x731], ["IFRIT_FIRE_BREATH", 0x8F3, 0x733],
            ["IFRIT_FIRE_RING", 0x8F4, 0x734], ["IFRIT_FIRE_PILLAR", 0x8F5, 0x735], ["IFRIT_CHARGE", 0x8F6, 0x73B],
        ],
        ps1Tones: [[RNO3, 2, 4, 1], [RNO3, 2, 6, 1], [RNZ1, 5, 0, 1], [RNZ1, 5, 4, 1]], ps1Pairs: true,
        cache: true,
    },
    {
        key: "rprs", out: "ST/TE4/SD_ZKTE4", header: "mods/sotn-ultimate/src/prison/rprs/mod_rprs_sfx.h",
        description: "the Soul Prison's own sounds (its stage bank, build/us/SD_ZKTE4)", stage: "SD_ROUGX.CRT",
        uncapped: [],
        sounds: [
            ["GARGOYLE_CLAW", 0x8FE, 0x725], ["GARGOYLE_DEBRIS", 0x8FF, 0x728], ["WRAITH_GRAB", 0x904, 0x72D],
            ["WRAITH_DRAIN", 0x905, 0x731], ["WRAITH_DEATH", 0x906, 0x733], ["WRAITH_VANISH", 0x907, 0x734],
            ["WIGHT_SLASH", 0x908, 0x735], ["WIGHT_DEATH", 0x909, 0x73B],
        ],
        ps1Tones: [[RNO2, 2, 8, 1], [RNO2, 2, 10, 1], [RNO2, 2, 12, 1]], ps1Pairs: true,
        cache: true,
        // room for its music's cache at the XA's rate (user, 2026-11-26): the
        // drain at 16 kHz (the Saturn's 22050), 1.75x (its RMS at 16 kHz)
        rateCap: { WRAITH_DRAIN: 16000 }, boost: { WRAITH_DRAIN: 1.75 },
    },
];

export interface StageResult {
    vh: Uint8Array;
    vb: Uint8Array;
    cap: number;
    cacheRate?: number; // the loop cache's rate, if it has one
}

const SILENT = (): Uint8Array => {
    const s = new Uint8Array(48);
    s[17] = 1;
    s[33] = 7;
    s.fill(0x77, 34);
    return s;
};

// gen_gdn_sounds.build at each rate cap until the bank fits
export async function buildStageBank(audio: () => Promise<AudioModule>, dsp: Dsp, saturn: Files,
                                     ps1: (p: string) => Promise<Uint8Array>, cfg: Record<string, SfxCfg>,
                                     b: StageBank, cacheWav?: Uint8Array | null,
                                     cacheId = 0): Promise<StageResult> {
    const ctx = await SfxContext.open(saturn, b.stage);
    const vabOf = async (p: string): Promise<Vab> => new Vab(await ps1(p + ".VH"), await ps1(p + ".VB"));
    for (const cap of RATE_CAPS) {
        const a = await audio();
        const vab = await vabOf(TEMPLATE);
        const template: Tone = { ...vab.tones.get(0)![4] }; // a used tone (attack, sustain)
        const blank: Tone = { ...vab.tones.get(0)![8] }; // an empty slot
        for (const p of vab.tones.keys()) {
            vab.tones.set(p, Array.from({ length: 16 }, () => ({ ...blank, prog: p, vag: 1 })));
        }
        vab.vags = [SILENT()];
        const take = (prog: number, tone: number): void => {
            if (vab.tones.get(prog)![tone].vag !== 1) {
                throw new Error(b.key + " sounds: slot taken (" + prog + ", " + tone + ")");
            }
        };
        for (const [src, prog, tone, div] of b.ps1Tones) {
            const sv = await vabOf(src);
            const st: Tone = { ...sv.tones.get(prog)![tone] };
            let body = sv.vags[st.vag - 1];
            const shift = div > 1 ? roundHalfEven(12 * dsp.log2(div)) : 0;
            if (div > 1) {
                const [pcm] = resample(dsp, decodeVag(body).slice(28), 44100, Math.floor(44100 / div));
                body = satxa(a, "vag", makeWav(Int16Array.from(pcm), Math.floor(44100 / div)), []);
                st.center += shift;
            }
            vab.vags.push(body);
            take(prog, tone);
            vab.tones.get(prog)![tone] = { ...st, prog, vag: vab.vags.length };
            const pair = tone < 15 ? { ...sv.tones.get(prog)![tone + 1] } : null;
            if (b.ps1Pairs && pair && pair.vag === sv.tones.get(prog)![tone].vag && pair.vol) {
                pair.center += shift;
                take(prog, tone + 1);
                vab.tones.get(prog)![tone + 1] = { ...pair, prog, vag: vab.vags.length };
            }
        }
        for (const [name, sat, id] of b.sounds) {
            const e = cfg[id.toString(16).toUpperCase()];
            if (e.vabid !== 3) {
                throw new Error(name + ": not a stage id");
            }
            const r = renderToPcm(dsp, ctx, sat, b.uncapped.includes(name) ? 44100
                                  : Math.min(cap, b.rateCap?.[name] ?? 44100));
            let peak = 1;
            for (const v of r.pcm) {
                peak = Math.max(peak, Math.abs(v));
            }
            // the id's table volume scales it: undo that, as far as the headroom allows
            const gain = Math.min(127.0 / e.volume * (b.boost?.[name] ?? 1), 32000.0 / peak);
            const wav = gain > 1.0 ? makeWav(Int16Array.from(r.pcm, (v) => roundHalfEven(v * gain)), r.rate)
                : makeWav(r.pcm, r.rate, r.ch);
            vab.vags.push(satxa(a, "vag", wav, []));
            const [c, f] = centre(dsp, e.note, r.rate);
            take(e.prog, e.tone);
            vab.tones.get(e.prog)![e.tone] = { ...template, prog: e.prog, vag: vab.vags.length, vol: 127, pan: 64,
                                               center: c, shift: f, min: 0, max: 127, adsr1: 0x80FF, adsr2: 0x5FC0 };
        }
        const [vh, vb] = vab.write();
        if (vb.length <= VB_LIMIT) {
            if (!b.cache || !cacheWav) {
                return { vh, vb, cap };
            }
            const r = addCache(a, dsp, vab, cacheWav, CACHE_PROG, template, cacheId, b.cacheAdsr2,
                               b.cacheRate ?? Infinity);
            if (b.cacheRate && r?.[2] !== b.cacheRate) {
                continue; // (the sounds a step lower)
            }
            if (!r) {
                throw new Error(b.key + ": the loop cache doesn't fit at any rate");
            }
            return { vh: r[0], vb: r[1], cap, cacheRate: r[2] };
        }
    }
    throw new Error(b.key + ": the sounds don't fit the bank at any rate cap");
}

// The loop cache's two tones (left, right: tones 0 and 1) in program prog of
// vab (a new one, with program 0's record, when it has none), at the highest
// of CACHE_RATES at which its VB still ends before CACHE_TOP, the bank marked
// (CACHE_MARK) with the track's first config id (VabHdr reserved0, +0x10:
// gen_saturn_music.py MOD_XA_CACHE_<KEY>; the resident module plays a cache
// only for its own track). The resident module keys the bank's last program
// (its VabHdr ps - 1): 8 in the Saturn stage banks, 9 where a retail bank's
// programs are all taken (the Entrance's, node/entrance_cache.ts and
// node/char_banks.ts). -> [vh, vb, rate], or null when it fits at no rate
export function addCache(a: AudioModule, dsp: Dsp, vab: Vab, cacheWav: Uint8Array, prog: number,
                         template: Tone, trackId: number, adsr2 = CACHE_ADSR2,
                         maxRate = Infinity): [Uint8Array, Uint8Array, number] | null {
    const ch = wavStereo(cacheWav);
    const nv = vab.vags.length;
    if (!vab.tones.has(prog)) {
        vab.programs[prog] = vab.programs[0].slice();
        vab.programs[prog][0] = 0;
        vab.tones.set(prog, Array.from({ length: 16 }, () => ({ ...template, prog, vag: 0, vol: 0 })));
    }
    for (const rate of CACHE_RATES.filter((r) => r <= maxRate)) {
        vab.vags.length = nv;
        const [c, f] = centre(dsp, CACHE_NOTE, rate);
        const tl = vab.tones.get(prog)!;
        for (let k = 0; k < 2; k++) {
            // (44100 Hz from the Saturn's audio, 37800 from an XA:
            // gen_saturn_music.py CACHE_FROM_XA)
            const pcm = emphasis(resample(dsp, ch[k], wavRate(cacheWav), rate)[0]);
            vab.vags.push(satxa(a, "vag", makeWav(Int16Array.from(pcm, (x) => roundHalfEven(x)), rate), []));
            // full volume, hard left / right; its release (CACHE_ADSR2) the
            // fade into the XA when the module keys it off
            tl[k] = { ...template, prog, vag: vab.vags.length, vol: 127, pan: k ? 127 : 0,
                      center: c, shift: f, min: 0, max: 127, adsr1: CACHE_ADSR1, adsr2 };
        }
        vab.programs[prog][0] = Math.max(vab.programs[prog][0], 2);
        vab.header.set(CACHE_MARK, 0x1C);
        vab.header[0x10] = trackId & 0xFF;
        vab.header[0x11] = trackId >> 8;
        const [cvh, cvb] = vab.write();
        if (cvb.length <= CACHE_TOP) {
            return [cvh, cvb, rate];
        }
    }
    vab.vags.length = nv;
    return null;
}

// a bank's cache marker (addCache)
export function hasCache(vh: Uint8Array): boolean {
    return CACHE_MARK.every((x, i) => vh[0x1C + i] === x);
}

// drop a sample from a bank: the tones after it renumbered, its own slots
// pointed at none (0)
function dropSample(vab: Vab, v: number): void {
    vab.vags.splice(v - 1, 1);
    for (const t of vab.tones.values()) {
        for (const tn of t) {
            if (tn.vag === v) {
                tn.vag = 0;
            } else if (tn.vag > v) {
                tn.vag--;
            }
        }
    }
}

// drop the samples no audible slot (volume > 0) plays: the ride bank's silent
// filler over Death's second sample (gen_no3_sounds.py ride_bank), a dub
// bank's padding (gen_psp_sfx.py). Only for a variant bank: DRA plays every
// slot of a retail one. -> the bytes freed
export function dropSilent(vab: Vab): number {
    let freed = 0;
    for (let v = vab.vags.length; v >= 1; v--) {
        let audible = false;
        for (const t of vab.tones.values()) {
            audible ||= t.some((tn) => tn.vag === v && tn.vol > 0);
        }
        if (!audible) {
            freed += vab.vags[v - 1].length;
            dropSample(vab, v);
        }
    }
    return freed;
}

// a cached bank with another track's cache instead: its cache's two samples
// (its last program's tones 0 and 1: addCache) and the samples no audible
// slot plays (dropSilent) dropped, the new cache added. -> [vh, vb, rate] or
// null
export function replaceCache(a: AudioModule, dsp: Dsp, vh: Uint8Array, vb: Uint8Array, cacheWav: Uint8Array,
                             template: Tone, trackId: number, adsr2 = CACHE_ADSR2,
                             maxRate = Infinity): [Uint8Array, Uint8Array, number] | null {
    if (!hasCache(vh)) {
        throw new Error("replaceCache: the bank has no cache");
    }
    const vab = new Vab(vh, vb);
    const prog = Math.max(...vab.tones.keys());
    const tl = vab.tones.get(prog)!;
    for (const v of [tl[0].vag, tl[1].vag].sort((x, y) => y - x)) { // (1-based)
        dropSample(vab, v);
    }
    dropSilent(vab);
    return addCache(a, dsp, vab, cacheWav, prog, template, trackId, adsr2, maxRate);
}

// a bank laid out as VH (PADDED_VH bytes) + VB with its VB padded to a fixed
// size by one blank sample grown with silent blocks (src/cen_sounds.ts
// finishCen, gen_cenp_sounds.py: CEN's banks at the retail size); every CEN
// bank DRA loads is laid out again in CEN_SECTORS, its VB ending at CACHE_TOP
// (the stage table's VB length, the stage file's: ST/CEN/SD_ZKCEN, which holds
// the Saturn Maria fight's loop cache)
const PADDED_VH = 4 * 2048;
export const CEN_SECTORS = (PADDED_VH + CACHE_TOP + 2047) >> 11;

// the blank sample: SILENT's 48 bytes after any number of zeros
function isBlank(v: Uint8Array): boolean {
    const s = SILENT();
    if (v.length < s.length || v.length % 16) {
        return false;
    }
    const o = v.length - s.length;
    return v.subarray(0, o).every((x) => x === 0) && s.every((x, i) => v[o + i] === x);
}

// a loop cache for cenPadded: the WAV (gen_saturn_music.py's), the tones'
// template (cacheTemplate), the track's first config id, a rate cap
export interface CenCache {
    wav: Uint8Array;
    template: Tone;
    trackId: number;
    maxRate?: number;
    adsr2?: number; // the cache tones' release (default CACHE_ADSR2)
    // dead tones (prog, tone): their sample goes before the cache is added
    // (every tone on it moves to the blank; only these may be heard)
    dead?: [number, number][];
}

// The Castle Center's banks at CEN's size: the blank padding sample back to
// its 48 bytes (dead data), with cache its loop cache added in a new last
// program (addCache; CEN's programs 0-7 are taken: 8; the Saturn Maria
// fight's), then the blank grown again so the VB ends at CACHE_TOP (the VH's
// sample sizes add up to it: DRA streams the stage's VB length, and
// SsVabTransBodyPartly fails past the VH's total). The other sounds stay as
// they were. A bank without a cache keeps its 8 programs: its VH is 512 bytes
// shorter than the stage table's VH length, read with zeros after it in its 4
// sectors (SsVabOpenHeadSticky reads only the programs its header counts).
// -> the bank laid out again (CEN_SECTORS sectors), its VH and VB, the
// cache's rate (0: none)
export function cenPadded(a: AudioModule, dsp: Dsp, data: Uint8Array, cache: CenCache | null):
        { data: Uint8Array; vh: Uint8Array; vb: Uint8Array; rate: number } {
    const dv = new DataView(data.buffer, data.byteOffset, data.byteLength);
    const vhLen = 32 + 128 * 16 + dv.getUint16(18, true) * 512 + 512;
    let total = 0;
    for (let i = 1; i <= dv.getUint16(22, true); i++) {
        total += dv.getUint16(vhLen - 512 + 2 * i, true) << 3;
    }
    if (hasCache(data)) {
        throw new Error("cenPadded: the bank already has a cache (rerun its generator first)");
    }
    const vab = new Vab(data.slice(0, vhLen), data.slice(PADDED_VH, PADDED_VH + total));
    const blanks = vab.vags.flatMap((v, i) => isBlank(v) ? [i] : []);
    if (blanks.length !== 1) {
        throw new Error("cenPadded: " + blanks.length + " blank samples, not one");
    }
    let blank = blanks[0];
    vab.vags[blank] = SILENT();
    let rate = 0;
    for (const [p, t] of cache?.dead ?? []) {
        const v = vab.tones.get(p)![t].vag; // (1-based)
        if (v === blank + 1) {
            continue; // (already gone)
        }
        for (const [q, tl] of vab.tones) {
            tl.forEach((x, k) => {
                if (x.vag === v) {
                    if (x.vol && !(cache!.dead!.some(([dp, dt]) => dp === q && dt === k))) {
                        throw new Error("cenPadded: sample " + v + " is heard by " + q + "/" + k);
                    }
                    x.vag = blank + 1;
                    x.vol = 0;
                }
            });
        }
        vab.vags.splice(v - 1, 1);
        for (const tl of vab.tones.values()) {
            for (const x of tl) {
                if (x.vag > v) {
                    x.vag--;
                }
            }
        }
        if (blank > v - 1) {
            blank--;
        }
    }
    if (cache) {
        const prog = Math.max(...vab.tones.keys()) + 1;
        if (prog !== vab.tones.size) {
            throw new Error("cenPadded: the programs aren't 0 to " + (prog - 1));
        }
        const r = addCache(a, dsp, vab, cache.wav, prog, cache.template, cache.trackId,
                           cache.adsr2 ?? CACHE_ADSR2,
                           cache.maxRate ?? Infinity);
        if (!r) {
            throw new Error("cenPadded: the loop cache doesn't fit at any rate");
        }
        rate = r[2];
    }
    const used = vab.vags.reduce((n, v) => n + v.length, 0);
    const grown = new Uint8Array(CACHE_TOP - used + vab.vags[blank].length);
    grown.set(vab.vags[blank], grown.length - vab.vags[blank].length);
    vab.vags[blank] = grown;
    const [vh, vb] = vab.write();
    if (vb.length !== CACHE_TOP || vh.length > PADDED_VH) {
        throw new Error("cenPadded: the bank's size");
    }
    const out = new Uint8Array(CEN_SECTORS * 2048);
    out.set(vh);
    out.set(vb, PADDED_VH);
    return { data: out, vh, vb, rate };
}

// the template addCache's tones take their other fields from (TEMPLATE's
// program 0 tone 4, as the Saturn banks')
export async function cacheTemplate(ps1: (p: string) => Promise<Uint8Array>): Promise<Tone> {
    const v = new Vab(await ps1(TEMPLATE + ".VH"), await ps1(TEMPLATE + ".VB"));
    return { ...v.tones.get(0)![4] };
}

// src/st/<key>/mod_<key>_sfx.h
export function stageHeader(b: StageBank): string {
    return ["// Generated by mods/sotn-ultimate/tools/gen_" + b.key + "_sounds.py, do not edit", "// " + b.description,
        ...b.sounds.map(([n, sat, id]) => "#define MOD_SFX_" + n + " 0x" + id.toString(16).toUpperCase() +
                        " // Saturn 0x" + sat.toString(16).toUpperCase())].join("\n") + "\n";
}

export function stageCfgIds(): number[] {
    return [...new Set(STAGE_BANKS.flatMap((b) => b.sounds.map(([, , id]) => id)))];
}
