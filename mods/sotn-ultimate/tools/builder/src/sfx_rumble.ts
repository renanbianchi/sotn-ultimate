// SPDX-License-Identifier: AGPL-3.0-or-later
// DualShock rumble patterns from the game's own sounds
// (mods/sotn-ultimate/tools/gen_sfx_rumble.py, ported step for step: every
// calculation there is integer or plain double + - * / sqrt in the same
// order, so both give the same bytes; node/test_sfx_rumble.ts checks it).
// The settings (thresholds, contexts, voice ids) come from the Python
// script's --config, carried in the manifest; the sounds from the disc
// being built. Output: the arrays of build/us/mod/resident/rumble_sfx.h,
// compiled into BIN/ULTIMATE.BIN (src/input/rumble.c).

export interface BankDesc {
    vh: [string, number]; // file, sector
    vb: [string, number] | null; // null: after the VH's sectors, same file
}

export interface RumbleContext {
    name: string;
    vab: number;
    bank: BankDesc;
    psp: BankDesc | null; // its PSP-dub copy (the tones it changes are voices)
    ids: number[] | null; // the ids it can play (null: all of its vab)
    exclude: number[];
}

export interface RumbleConfig {
    tuning: Record<string, number>;
    contexts: RumbleContext[];
    stageMap: number[];
    voiceIds: number[];
    // gen_sfx_rumble.FIXED_NAMES: [id, pattern] for the common bank's sounds
    // given a fixed pattern where the analysis gives none
    fixed?: [number, number[]][];
    dra: { sfxData: number; sfxCount: number; scripts: number; scriptCount: number };
}

export type Reader = (p: string) => Promise<Uint8Array>;

export interface RumbleRow {
    ctx: string;
    id: number;
    why: string;
    score: number;
    pattern: Uint8Array;
}

const SECTOR = 2048;
const u16 = (b: Uint8Array, o: number): number => b[o] | (b[o + 1] << 8);
const s16 = (b: Uint8Array, o: number): number => (u16(b, o) << 16) >> 16;
const u32 = (b: Uint8Array, o: number): number => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const floorDiv = (a: number, b: number): number => Math.floor(a / b);

function sameBytes(a: Uint8Array, b: Uint8Array): boolean {
    if (a.length !== b.length) {
        return false;
    }
    for (let i = 0; i < a.length; i++) {
        if (a[i] !== b[i]) {
            return false;
        }
    }
    return true;
}

type ToneInfo = [number, number, number, number, number, number]; // vol, center, shift, adsr1, adsr2, vag

class Bank {
    mvol: number;
    progTones: number[] = [];
    progVol: number[] = [];
    tones = new Map<number, Uint8Array[]>();
    vags: Uint8Array[] = [new Uint8Array(0)];

    constructor(vh: Uint8Array, vb: Uint8Array) {
        if (u32(vh, 0) !== 0x56414270) {
            throw new Error("sfx_rumble: not a VH");
        }
        this.mvol = vh[24];
        for (let p = 0; p < 128; p++) {
            this.progTones.push(vh[32 + p * 16]);
            this.progVol.push(vh[33 + p * 16]);
        }
        let off = 32 + 2048;
        for (let p = 0; p < 128; p++) {
            if (this.progTones[p] === 0) {
                continue;
            }
            const tl: Uint8Array[] = [];
            for (let t = 0; t < 16; t++) {
                tl.push(vh.subarray(off + t * 32, off + t * 32 + 32));
            }
            this.tones.set(p, tl);
            off += 512;
        }
        const vs = u16(vh, 22);
        let pos = 0;
        for (let i = 1; i <= vs; i++) {
            const n = u16(vh, off + i * 2) << 3;
            this.vags.push(vb.subarray(pos, Math.min(vb.length, pos + n)));
            pos += n;
        }
    }

    tone(prog: number, tone: number): ToneInfo | null {
        const tl = this.tones.get(prog);
        if (!tl || tone > 15) {
            return null;
        }
        const r = tl[tone];
        const vag = s16(r, 22);
        if (vag <= 0 || vag >= this.vags.length) {
            return null;
        }
        return [r[2], r[4], r[5], u16(r, 16), u16(r, 18), vag];
    }
}

async function loadBank(read: Reader, d: BankDesc): Promise<Bank> {
    const data = await read(d.vh[0]);
    const at = d.vh[1] * SECTOR;
    const n = 32 + 2048 + u16(data, at + 18) * 512 + 512;
    const vh = data.subarray(at, at + n);
    const vb = d.vb === null ? data.subarray(at + Math.ceil(n / SECTOR) * SECTOR)
        : (await read(d.vb[0])).subarray(d.vb[1] * SECTOR);
    return new Bank(vh, vb);
}

// (prog, tone) keys ("p,t") whose sample or volume the PSP-dub copy changed
function voiceTones(a: Bank, b: Bank): Set<string> {
    const out = new Set<string>();
    const total = (x: Bank): number => x.vags.reduce((s, v) => s + v.length, 0);
    if (a.progTones.some((v, i) => v !== b.progTones[i]) || a.vags.length !== b.vags.length || total(a) !== total(b)) {
        return out;
    }
    for (const p of [...a.tones.keys()].sort((x, y) => x - y)) {
        if (!b.tones.has(p)) {
            continue;
        }
        for (let t = 0; t < 16; t++) {
            const x = a.tone(p, t);
            const y = b.tone(p, t);
            if (!x) {
                continue;
            }
            if (!y || x[0] !== y[0] || !sameBytes(a.vags[x[5]], b.vags[y[5]])) {
                out.add(p + "," + t);
            }
        }
    }
    return out;
}

const K0 = [0, 60, 115, 98, 122];
const K1 = [0, 0, -52, -55, -60];

function decode(vag: Uint8Array): { x: number[]; looped: boolean } {
    const out: number[] = [];
    let o = 0;
    let oo = 0;
    let looped = false;
    for (let k = 0; k < vag.length - 15; k += 16) {
        const f = Math.min((vag[k] >> 4) & 7, 4);
        const r = vag[k] & 15;
        const fl = vag[k + 1];
        for (let i = 0; i < 28; i++) {
            let t = (vag[k + 2 + (i >> 1)] >> ((i & 1) * 4)) & 15;
            if (t >= 8) {
                t -= 16;
            }
            let s = ((t << 12) >> r) + ((o * K0[f] + oo * K1[f] + 32) >> 6);
            s = Math.max(-32768, Math.min(32767, s));
            oo = o;
            o = s;
            out.push(s);
        }
        if (fl & 1) {
            looped = (fl & 2) !== 0;
            break;
        }
    }
    return { x: out, looped };
}

function loopStart(vag: Uint8Array): number {
    let n = 0;
    for (let k = 0; k < vag.length - 15; k += 16) {
        if (vag[k + 1] & 4) {
            return n;
        }
        if (vag[k + 1] & 1) {
            break;
        }
        n += 28;
    }
    return 0;
}

function adsr(a1: number, a2: number, frames: number): number[] {
    const ar = (a1 >> 8) & 0x7F;
    const aexp = a1 >> 15;
    const dr = ((a1 >> 4) & 0xF) << 2;
    const sl = Math.min(0x7FFF, ((a1 & 0xF) + 1) * 0x800);
    const sr = (a2 >> 6) & 0x7F;
    const sexp = a2 >> 15;
    const sdec = (a2 >> 14) & 1;
    let lvl = 0;
    let phase = 0;
    let t = 0;
    let nxt = 735;
    const out: number[] = [];
    const total = frames * 735;
    while (t < total && out.length < frames) {
        let rate;
        let dec;
        let ex;
        if (phase === 0) {
            [rate, dec, ex] = [ar, 0, aexp];
        } else if (phase === 1) {
            [rate, dec, ex] = [dr, 1, 1];
        } else {
            [rate, dec, ex] = [sr, sdec, sexp];
        }
        const sh = rate >> 2;
        let step = dec ? -8 + (rate & 3) : 7 - (rate & 3);
        let cyc = 2 ** Math.max(0, sh - 11);
        step = step * 2 ** Math.max(0, 11 - sh);
        if (ex && !dec && lvl > 0x6000) {
            cyc *= 4;
        }
        if (ex && dec) {
            step = floorDiv(step * lvl, 0x8000);
        }
        if (phase === 2 && step === 0) {
            break;
        }
        lvl = Math.max(0, Math.min(0x7FFF, lvl + step));
        if (phase === 0 && lvl >= 0x7FFF) {
            phase = 1;
        } else if (phase === 1 && lvl <= sl) {
            phase = 2;
        }
        while (nxt <= t && out.length < frames) {
            out.push(lvl);
            nxt += 735;
        }
        t += cyc;
    }
    while (out.length < frames) {
        out.push(lvl);
    }
    return out;
}

const SEMI = [65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072];

function pitch(note: number, center: number, shift: number): number {
    const total = (note - center) * 128 + shift;
    const octave = floorDiv(total, 1536);
    const rem = total - octave * 1536;
    const i = floorDiv(rem, 128);
    const q = SEMI[i] + floorDiv((SEMI[i + 1] - SEMI[i]) * (rem % 128), 128);
    const p = octave >= 0 ? floorDiv(4096 * q * 2 ** octave, 65536) : floorDiv(4096 * q, 65536 * 2 ** -octave);
    return Math.max(1, Math.min(0x3FFF, p));
}

interface Feat {
    lf: number;
    bright: number;
    H: number;
    thud: boolean;
    held: boolean;
    lag: number;
}

type Note = [number[], Feat] | null;

class Analyser {
    T: Record<string, number>;
    dec = new Map<Uint8Array, { x: number[]; looped: boolean; ls: number }>();
    env = new Map<string, number[]>();
    notes = new Map<Bank, Map<string, Note>>();

    constructor(t: Record<string, number>) {
        this.T = t;
    }

    samples(vag: Uint8Array): { x: number[]; looped: boolean; ls: number } {
        let r = this.dec.get(vag);
        if (!r) {
            const d = decode(vag);
            r = { x: d.x, looped: d.looped, ls: loopStart(vag) };
            this.dec.set(vag, r);
        }
        return r;
    }

    note(bk: Bank, prog: number, tone: number, note: number, vol: number): Note {
        const tn = bk.tone(prog, tone);
        if (!tn || vol <= 0) {
            return null;
        }
        if (!this.notes.has(bk)) {
            this.notes.set(bk, new Map());
        }
        const cache = this.notes.get(bk)!;
        const key = prog + "," + tone + "," + note + "," + vol;
        if (cache.has(key)) {
            return cache.get(key)!;
        }
        const r = this.render(bk, prog, tn, note, vol);
        cache.set(key, r);
        return r;
    }

    render(bk: Bank, prog: number, tn: ToneInfo, note: number, vol: number): Note {
        const T = this.T;
        const [tvol, center, shift, a1, a2, vag] = tn;
        const smp = this.samples(bk.vags[vag]);
        let x = smp.x;
        if (x.length === 0) {
            return null;
        }
        const P = pitch(note, center, shift);
        const F = T.renderFrames;
        const need = floorDiv(F * P * 735, 4096) + 1;
        if (smp.looped && x.length < need) {
            const body = smp.ls < x.length ? x.slice(smp.ls) : x.slice(x.length - 28);
            const reps = floorDiv(need - x.length, body.length) + 1;
            const y = x.slice();
            for (let k = 0; k < reps; k++) {
                for (const v of body) {
                    y.push(v);
                }
            }
            x = y;
        }
        x = x.slice(0, need);
        const n = x.length;
        const bounds: number[] = [];
        for (let k = 0; k <= F; k++) {
            bounds.push(Math.min(floorDiv(k * P * 735, 4096), n));
        }
        let nfr = 0;
        while (nfr < F && bounds[nfr] < n) {
            nfr++;
        }
        const csq = new Float64Array(n + 1);
        for (let i = 0; i < n; i++) {
            csq[i + 1] = csq[i] + x[i] * x[i];
        }
        const ekey = a1 + "," + a2;
        if (!this.env.has(ekey)) {
            this.env.set(ekey, adsr(a1, a2, F));
        }
        const env = this.env.get(ekey)!;
        const g = (vol * tvol * bk.progVol[prog] * bk.mvol) / 260144641.0;
        const lev: number[] = [];
        for (let k = 0; k < nfr; k++) {
            const a = bounds[k];
            const b = bounds[k + 1];
            if (b <= a) {
                lev.push(0.0);
                continue;
            }
            const ms = (csq[b] - csq[a]) / (b - a);
            lev.push(((Math.sqrt(ms) / 32768.0) * (env[k] / 32767.0)) * g);
        }
        if (lev.length === 0) {
            return null;
        }
        let pk = 0;
        for (let k = 0; k < nfr; k++) {
            if (lev[k] > lev[pk]) {
                pk = k;
            }
        }
        const f0 = Math.max(0, pk - 3);
        const seg = x.slice(bounds[f0], bounds[Math.min(F, f0 + 24)]);
        let lf = 0.0;
        let bright = 0.0;
        let H = 0.0;
        let thud = false;
        let lag = 0;
        if (seg.length > 64) {
            const L = Math.max(1, floorDiv(443 * 44100 * P, 1000 * 4096 * T.lfHz));
            const c1 = new Float64Array(seg.length + 1);
            for (let i = 0; i < seg.length; i++) {
                c1[i + 1] = c1[i] + seg[i];
            }
            const n1 = seg.length + 1 - L;
            if (n1 > 0) {
                const c2 = new Float64Array(n1 + 1);
                for (let i = 0; i < n1; i++) {
                    c2[i + 1] = c2[i] + (c1[i + L] - c1[i]);
                }
                const n2 = n1 + 1 - L;
                if (n2 > 0) {
                    let el = 0;
                    for (let i = 0; i < n2; i++) {
                        const v = floorDiv(c2[i + L] - c2[i], L * L);
                        el += v * v;
                    }
                    let e = 0;
                    for (let i = 2 * L - 2; i < seg.length; i++) {
                        e += seg[i] * seg[i];
                    }
                    if (e > 0) {
                        lf = el / e;
                    }
                }
            }
            let e = 0;
            for (const v of seg) {
                e += v * v;
            }
            if (e > 0) {
                let dd = 0;
                for (let i = 1; i < seg.length; i++) {
                    const d = seg[i] - seg[i - 1];
                    dd += d * d;
                }
                const dr = dd / e;
                bright = (((44100.0 * P) / 4096.0) * Math.sqrt(dr)) / 6.283185307179586;
            }
            let D;
            [H, lag, D] = this.periodicity(x, bounds, lev, pk, nfr, P);
            if (H >= T.hVoice && lag > 0 && lf >= T.thudLf && lag * T.thudHz * 4096 * D > 44100 * P) {
                thud = true;
            }
        }
        const held = smp.looped && nfr === F && lev[F - 1] >= lev[pk] * T.heldRatio;
        return [lev, { lf, bright, H, thud, held, lag }];
    }

    periodicity(x: number[], bounds: number[], lev: number[], pk: number, nfr: number, P: number): [number, number, number] {
        const D = Math.max(1, floorDiv(P * 44100 + floorDiv(4096 * 11025, 2), 4096 * 11025));
        const nd = floorDiv(x.length, D);
        if (nd < 8) {
            return [0.0, 0, D];
        }
        const dsig = new Float64Array(nd);
        for (let i = 0; i < nd; i++) {
            let s = 0;
            for (let j = 0; j < D; j++) {
                s += x[i * D + j];
            }
            dsig[i] = s;
        }
        const wl = floorDiv(P * 44100 * 4, 4096 * 100 * D);
        const lo = Math.max(2, floorDiv(P * 44100, 4096 * 1000 * D));
        const hi = floorDiv(P * 44100, 4096 * 70 * D);
        const hs: number[] = [];
        let lag0 = 0;
        if (wl <= hi + 8) {
            return [0.0, 0, D];
        }
        let k = pk;
        while (k < nfr && hs.length < 6) {
            if (lev[k] < lev[pk] * 0.1) {
                k += 2;
                continue;
            }
            const s0 = floorDiv(bounds[k], D);
            if (s0 + wl + hi > nd) {
                break;
            }
            let e0 = 0;
            for (let i = 0; i < wl; i++) {
                e0 += dsig[s0 + i] * dsig[s0 + i];
            }
            if (e0 <= 0) {
                k += 2;
                continue;
            }
            let best = 0.0;
            let bl = 0;
            let z = 0;
            for (let lg = 1; lg <= hi; lg++) {
                let xc = 0;
                for (let i = 0; i < wl; i++) {
                    xc += dsig[s0 + i] * dsig[s0 + lg + i];
                }
                if (z === 0) {
                    if (xc < 0) {
                        z = lg;
                    }
                    continue;
                }
                if (lg < lo) {
                    continue;
                }
                let eb = 0;
                for (let i = 0; i < wl; i++) {
                    eb += dsig[s0 + lg + i] * dsig[s0 + lg + i];
                }
                if (eb <= 0) {
                    continue;
                }
                const r = xc / Math.sqrt(e0 * eb);
                if (r > best) {
                    best = r;
                    bl = lg;
                }
            }
            if (hs.length === 0) {
                lag0 = bl;
            }
            hs.push(best);
            k += 2;
        }
        if (hs.length === 0) {
            return [0.0, 0, D];
        }
        hs.sort((a, b) => a - b);
        return [hs[floorDiv(hs.length - 1, 2)], lag0, D];
    }

    pattern(lev: number[], feat: Feat): [string, Uint8Array, number] {
        const T = this.T;
        const none = new Uint8Array(0);
        let pk = 0;
        for (let k = 0; k < lev.length; k++) {
            if (lev[k] > lev[pk]) {
                pk = k;
            }
        }
        const peak = lev[pk];
        const s0 = Math.sqrt(T.level0);
        const s1 = Math.sqrt(T.level1);
        let strength = (Math.sqrt(peak) - s0) / (s1 - s0);
        strength = strength < 0 ? 0.0 : strength > 1 ? 1.0 : strength;
        let w = feat.lf / T.weightLf;
        w = w > 1 ? 1.0 : w;
        const weight = T.weightFloor + (1.0 - T.weightFloor) * w;
        const score = strength * weight;
        if (feat.held) {
            return ["held", none, score];
        }
        if (feat.H >= T.hVoice && !feat.thud) {
            return ["tonal", none, score];
        }
        if (feat.bright > T.thinHz && feat.lf < T.thinLf) {
            return ["thin", none, score];
        }
        if (score < T.minScore) {
            return ["weak", none, score];
        }
        const n = Math.min(lev.length, T.maxFrames);
        let big: number[] = [];
        let onset = 1.0;
        const sref = Math.sqrt(T.level1);
        for (let k = 0; k < n; k++) {
            let s = Math.sqrt(lev[k]) / sref;
            s = s > 1 ? 1.0 : s;
            s = (s * weight) * (T.sustain + (1.0 - T.sustain) * onset);
            onset = (onset * T.onsetDecay) / 15.0;
            if (s < T.bigCut) {
                big.push(0);
            } else {
                let u = (s - T.bigCut) / (1.0 - T.bigCut);
                u = u > 1 ? 1.0 : u;
                const v = T.bigMin + Math.floor((255 - T.bigMin) * u);
                big.push(Math.min(15, (v + 8) >> 4));
            }
        }
        while (big.length && big[big.length - 1] === 0) {
            big.pop();
        }
        let first = 0;
        while (first < big.length && big[first] === 0) {
            first++;
        }
        big = big.slice(first);
        for (let k = 1; k < big.length - 1; k++) {
            if (big[k] === 0 && big[k - 1] && big[k + 1]) {
                big[k] = big[k - 1];
            }
        }
        if (big.length === 0) {
            return ["below floor", none, score];
        }
        const after = lev[Math.min(lev.length - 1, pk + 6)];
        const sharp = pk <= 2 && after <= peak * T.smallDrop;
        const steps: [number, number, number][] = [];
        for (let k = 0; k < big.length; k++) {
            const sm = sharp && k < T.smallFrames ? 1 : 0;
            const last = steps[steps.length - 1];
            if (last && last[1] === big[k] && last[2] === sm && last[0] < 8) {
                last[0]++;
            } else {
                steps.push([1, big[k], sm]);
            }
        }
        const out = new Uint8Array(steps.length + 1);
        steps.forEach(([f, b, s], i) => {
            out[i] = ((b & 15) << 4) | (s << 3) | (f - 1);
        });
        return ["rumble", out, score];
    }
}

// -> the arrays (name -> element size, values) and a row per id looked at
export async function buildSfxRumble(cfg: RumbleConfig, read: Reader):
    Promise<{ arrays: Map<string, { size: number; values: number[] }>; rows: RumbleRow[] }> {
    const T = cfg.tuning;
    const dra = await read("DRA.BIN");
    const d = cfg.dra;
    const sfx: number[][] = [];
    for (let i = 0; i < d.sfxCount; i++) {
        const o = d.sfxData + i * 7;
        sfx.push([dra[o], dra[o + 1], dra[o + 2], dra[o + 3] & 0x7F, dra[o + 5]]);
    }
    const scripts: number[][][] = [];
    for (let i = 0; i < d.scriptCount; i++) {
        const ptr = u32(dra, d.scripts + i * 4);
        const steps: number[][] = [];
        let at = ptr - 0x800A0000;
        let t = 0;
        if (at >= 0 && at < dra.length) {
            while (steps.length < 64 && dra[at] !== 0xFF) {
                const [vab, prog, note, tone, vol, wait] = dra.subarray(at, at + 6);
                steps.push([t, vab, prog, note, tone, vol]);
                t += wait + 1;
                at += 6;
            }
        }
        scripts.push(steps);
    }
    const an = new Analyser(T);
    const voiceIds = new Set(cfg.voiceIds);
    const fixed = new Map<number, Uint8Array>((cfg.fixed ?? []).map(([sid, p]) => [sid, Uint8Array.from(p)]));
    let common: Bank | null = null;
    const pats: number[] = [];
    const patAt = new Map<string, number>();
    const keys: number[] = [];
    const ctxStart: number[] = [];
    const rows: RumbleRow[] = [];
    for (let ci = 0; ci < cfg.contexts.length; ci++) {
        const c = cfg.contexts[ci];
        ctxStart.push(keys.length / 3);
        const bk = await loadBank(read, c.bank);
        if (ci === 0) {
            common = bk;
        }
        const vt = c.psp ? voiceTones(bk, await loadBank(read, c.psp)) : new Set<string>();
        const allow = c.ids !== null ? new Set(c.ids) : null;
        const excl = new Set([...voiceIds, ...c.exclude]);
        for (let idx = 1; idx < d.sfxCount; idx++) {
            const sid = 0x600 + idx;
            const [vabid, prog, note, vol, tone] = sfx[idx];
            if (allow !== null && !allow.has(sid)) {
                continue;
            }
            let steps: number[][];
            if (vabid === 9) {
                if (prog + 1 >= scripts.length) {
                    continue;
                }
                steps = scripts[prog + 1];
                const vabs = steps.map((s) => s[1]).filter((v) => v === 1 || v === 2 || v === 3);
                if ((vabs.length ? Math.max(...vabs) : 0) !== c.vab) {
                    continue;
                }
            } else if (vabid !== c.vab) {
                continue;
            } else {
                steps = [[0, vabid, prog, note, tone, 127]];
            }
            if (excl.has(sid)) {
                rows.push({ ctx: c.name, id: sid, why: "voice/ui name", score: 0, pattern: new Uint8Array(0) });
                continue;
            }
            const levs: [number, number[]][] = [];
            let best: Feat | null = null;
            let bestPk = -1.0;
            let voiced = false;
            for (const [t0, vab, p2, n2, t2, svol] of steps) {
                const b = vab === c.vab ? bk : vab === 0 ? common : null;
                if (!b) {
                    continue;
                }
                if (b === bk && vt.has(p2 + "," + t2)) {
                    voiced = true;
                }
                const r = an.note(b, p2, t2, n2, floorDiv(vol * svol, 127));
                if (!r) {
                    continue;
                }
                const [lev, feat] = r;
                levs.push([t0, lev]);
                const pk = Math.max(...lev);
                if (pk > bestPk) {
                    best = feat;
                    bestPk = pk;
                }
            }
            if (voiced) {
                rows.push({ ctx: c.name, id: sid, why: "voice tone", score: 0, pattern: new Uint8Array(0) });
                continue;
            }
            if (levs.length === 0) {
                continue;
            }
            const n = Math.min(T.renderFrames, Math.max(...levs.map(([t0, lev]) => t0 + lev.length)));
            const acc = new Array<number>(n).fill(0.0);
            for (const [t0, lev] of levs) {
                for (let k = 0; k < lev.length; k++) {
                    if (t0 + k < n) {
                        acc[t0 + k] = acc[t0 + k] + lev[k] * lev[k];
                    }
                }
            }
            const mixed = acc.map((v) => Math.sqrt(v));
            let [why, pat, score] = an.pattern(mixed, best!);
            if (!pat.length && ci === 0 && fixed.has(sid)) {
                why = "fixed";
                pat = fixed.get(sid)!;
            }
            rows.push({ ctx: c.name, id: sid, why, score, pattern: pat });
            if (!pat.length) {
                continue;
            }
            const pk = Array.from(pat).join(",");
            if (!patAt.has(pk)) {
                patAt.set(pk, pats.length);
                pats.push(...pat);
            }
            const off = patAt.get(pk)!;
            if (off >= 1 << 14 || idx >= 1 << 10) {
                throw new Error("sfx_rumble: table too large");
            }
            keys.push(idx & 0xFF, (idx >> 8) | ((off >> 8) << 2), off & 0xFF);
        }
    }
    ctxStart.push(keys.length / 3);
    const arrays = new Map<string, { size: number; values: number[] }>([
        ["g_RumbleSfxPat", { size: 1, values: pats }],
        ["g_RumbleSfxKey", { size: 1, values: keys }],
        ["g_RumbleSfxCtx", { size: 2, values: ctxStart }],
        ["g_RumbleSfxStage", { size: 1, values: cfg.stageMap }],
    ]);
    return { arrays, rows };
}
