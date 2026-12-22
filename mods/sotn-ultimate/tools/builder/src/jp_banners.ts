// SPDX-License-Identifier: AGPL-3.0-or-later
// The Japanese dub's area name banners' pictures (TypeScript port of
// mods/sotn-ultimate/tools/jp_banners.py, byte for byte): from the player's
// US disc (its leftover Japanese banners, the file select's Japanese names)
// and Saturn disc (its banners, TITLE.PRG's names, KANJI.FON). Each picture
// is the 128x128 4bpp page in DecompressData's format (banner_font.compress);
// the release puts them in their slots of BIN/ARC_F2.BIN (node/make_hollow.ts).
import { SaturnStage } from "./saturn_sprites.ts";

type Read = (path: string) => Promise<Uint8Array>;

function check(ok: boolean, what: string): void {
    if (!ok) {
        throw new Error("jp_banners: " + what);
    }
}

// --- a 2-D float image (numpy's float arrays as jp_banners.py uses them) ---
class G {
    h: number;
    w: number;
    d: Float64Array;

    constructor(h: number, w: number, d?: Float64Array) {
        this.h = h;
        this.w = w;
        this.d = d ?? new Float64Array(h * w);
    }

    at(y: number, x: number): number {
        return this.d[y * this.w + x];
    }

    set(y: number, x: number, v: number): void {
        this.d[y * this.w + x] = v;
    }

    copy(): G {
        return new G(this.h, this.w, this.d.slice());
    }

    // numpy a[y0:y1, x0:x1] (bounds clamped as slices are)
    sub(y0: number, y1: number, x0: number = 0, x1: number = this.w): G {
        const cl = (v: number, n: number): number => (v < 0 ? Math.max(0, n + v) : Math.min(v, n));
        y0 = cl(y0, this.h);
        y1 = Math.max(y0, cl(y1, this.h));
        x0 = cl(x0, this.w);
        x1 = Math.max(x0, cl(x1, this.w));
        const o = new G(y1 - y0, x1 - x0);
        for (let y = 0; y < o.h; y++) {
            for (let x = 0; x < o.w; x++) {
                o.d[y * o.w + x] = this.d[(y0 + y) * this.w + x0 + x];
            }
        }
        return o;
    }

    colMax(): number[] {
        const m: number[] = [];
        for (let x = 0; x < this.w; x++) {
            let v = -Infinity;
            for (let y = 0; y < this.h; y++) {
                v = Math.max(v, this.d[y * this.w + x]);
            }
            m.push(v);
        }
        return m;
    }

    rowMax(): number[] {
        const m: number[] = [];
        for (let y = 0; y < this.h; y++) {
            let v = -Infinity;
            for (let x = 0; x < this.w; x++) {
                v = Math.max(v, this.d[y * this.w + x]);
            }
            m.push(v);
        }
        return m;
    }

    // band.sum(axis=0): row by row
    colSum(): number[] {
        const s = new Array<number>(this.w).fill(0);
        for (let y = 0; y < this.h; y++) {
            for (let x = 0; x < this.w; x++) {
                s[x] += this.d[y * this.w + x];
            }
        }
        return s;
    }

    // a[y:y+h, x:x+w] = np.maximum(a[...], b) (b clipped to a)
    maxInto(b: G, y: number, x: number): void {
        for (let r = 0; r < b.h && y + r < this.h; r++) {
            for (let c = 0; c < b.w && x + c < this.w; c++) {
                const i = (y + r) * this.w + x + c;
                this.d[i] = Math.max(this.d[i], b.d[r * b.w + c]);
            }
        }
    }

    put(b: G, y: number, x: number): void {
        for (let r = 0; r < b.h; r++) {
            for (let c = 0; c < b.w; c++) {
                this.d[(y + r) * this.w + x + c] = b.d[r * b.w + c];
            }
        }
    }
}

const nonzero = (a: number[], f: (v: number) => boolean): number[] =>
    a.flatMap((v, i) => (f(v) ? [i] : []));

function hstack(gs: G[]): G {
    const h = gs[0].h;
    const o = new G(h, gs.reduce((s, g) => s + g.w, 0));
    let x = 0;
    for (const g of gs) {
        check(g.h === h, "hstack heights");
        o.put(g, 0, x);
        x += g.w;
    }
    return o;
}

// --- Pillow's resampling (Resample.c), 8-bit grey ---------------------------
const PRECISION_BITS = 32 - 8 - 2;

function sinc(x: number): number {
    if (x === 0) {
        return 1;
    }
    x *= Math.PI;
    return Math.sin(x) / x;
}

function lanczos(x: number): number {
    return -3 <= x && x < 3 ? sinc(x) * sinc(x / 3) : 0;
}

function coeffs(inSize: number, outSize: number): { ksize: number; bounds: number[]; kk: Int32Array } {
    const scale = inSize / outSize;
    const filterscale = Math.max(scale, 1);
    const support = 3 * filterscale;
    const ksize = Math.ceil(support) * 2 + 1;
    const pre = new Float64Array(outSize * ksize);
    const bounds: number[] = [];
    for (let xx = 0; xx < outSize; xx++) {
        const center = (xx + 0.5) * scale;
        let ww = 0;
        const ss = 1 / filterscale;
        let xmin = Math.trunc(center - support + 0.5);
        if (xmin < 0) {
            xmin = 0;
        }
        let xmax = Math.trunc(center + support + 0.5);
        if (xmax > inSize) {
            xmax = inSize;
        }
        xmax -= xmin;
        for (let x = 0; x < xmax; x++) {
            const w = lanczos((x + xmin - center + 0.5) * ss);
            pre[xx * ksize + x] = w;
            ww += w;
        }
        for (let x = 0; x < xmax; x++) {
            if (ww !== 0) {
                pre[xx * ksize + x] /= ww;
            }
        }
        bounds.push(xmin, xmax);
    }
    const kk = new Int32Array(pre.length);
    for (let i = 0; i < pre.length; i++) {
        kk[i] = pre[i] < 0 ? Math.trunc(-0.5 + pre[i] * (1 << PRECISION_BITS))
            : Math.trunc(0.5 + pre[i] * (1 << PRECISION_BITS));
    }
    return { ksize, bounds, kk };
}

function clip8(v: number): number {
    if (v >= (1 << PRECISION_BITS) * 256) {
        return 255;
    }
    if (v <= 0) {
        return 0;
    }
    return Math.floor(v / (1 << PRECISION_BITS));
}

// Image.resize((w, h), LANCZOS) of an 8-bit grey image (rows of bytes)
function lanczosResize(src: Uint8Array, sw: number, sh: number, w: number, h: number): Uint8Array {
    let cur = src;
    let cw = sw;
    if (w !== sw) {
        const { ksize, bounds, kk } = coeffs(sw, w);
        const o = new Uint8Array(w * sh);
        for (let y = 0; y < sh; y++) {
            for (let xx = 0; xx < w; xx++) {
                const xmin = bounds[2 * xx];
                const xmax = bounds[2 * xx + 1];
                let ss = 1 << (PRECISION_BITS - 1);
                for (let x = 0; x < xmax; x++) {
                    ss += cur[y * cw + x + xmin] * kk[xx * ksize + x];
                }
                o[y * w + xx] = clip8(ss);
            }
        }
        cur = o;
        cw = w;
    }
    if (h !== sh) {
        const { ksize, bounds, kk } = coeffs(sh, h);
        const o = new Uint8Array(cw * h);
        for (let yy = 0; yy < h; yy++) {
            const ymin = bounds[2 * yy];
            const ymax = bounds[2 * yy + 1];
            for (let x = 0; x < cw; x++) {
                let ss = 1 << (PRECISION_BITS - 1);
                for (let y = 0; y < ymax; y++) {
                    ss += cur[(y + ymin) * cw + x] * kk[yy * ksize + y];
                }
                o[yy * cw + x] = clip8(ss);
            }
        }
        cur = o;
    }
    return cur;
}

// jp_banners.resize: to height h, the width in proportion
function resize(g: G, h: number): G {
    const w = Math.max(1, pyRound((g.w * h) / g.h));
    const u8 = new Uint8Array(g.d.length);
    for (let i = 0; i < u8.length; i++) {
        u8[i] = Math.trunc(Math.min(1, Math.max(0, g.d[i])) * 255);
    }
    const r = lanczosResize(u8, g.w, g.h, w, h);
    const o = new G(h, w);
    for (let i = 0; i < r.length; i++) {
        o.d[i] = Math.min(1, Math.max(0, r[i] / 255));
    }
    return o;
}

// Python's round(): halves to even
function pyRound(v: number): number {
    const f = Math.floor(v);
    const d = v - f;
    return d > 0.5 ? f + 1 : d < 0.5 ? f : f % 2 === 0 ? f : f + 1;
}

// --- the sources -------------------------------------------------------------
// DRA DecompressData (banner_font.decompress): 128x128 nibbles
function decompress(d: Uint8Array, src: number): number[] {
    const dic = d.subarray(src, src + 8);
    let rp = (src + 8) * 2;
    const out: number[] = [];
    const rn = (): number => {
        const b = d[rp >> 1];
        const v = rp & 1 ? b & 15 : b >> 4;
        rp++;
        return v;
    };
    const rep = (v: number, n: number): void => {
        for (let i = 0; i < n; i++) {
            out.push(v);
        }
    };
    while (out.length < 0x4000) {
        const op = rn();
        if (op === 0) {
            const a = rn();
            const b = rn();
            rep(0, a * 16 + b + 0x13);
        } else if (op === 1) {
            out.push(rn());
        } else if (op === 2) {
            rep(rn(), 2);
        } else if (op === 3) {
            const a = rn();
            out.push(a, rn());
        } else if (op === 4) {
            const a = rn();
            const b = rn();
            out.push(a, b, rn());
        } else if (op === 5) {
            const c = rn();
            rep(c, rn() + 3);
        } else if (op === 6) {
            rep(0, rn() + 3);
        } else if (op <= 14) {
            const ch = dic[op - 7];
            if ((ch & 0xf0) === 0x20) {
                rep(ch & 15, 2);
            } else if ((ch & 0xf0) === 0x10) {
                out.push(ch & 15);
            } else if ((ch & 0xf0) === 0x60) {
                rep(0, (ch & 15) + 3);
            }
        } else {
            break;
        }
    }
    while (out.length < 0x4000) {
        out.push(0);
    }
    return out.slice(0, 0x4000);
}

// banner_font.compress: 128x128 nibbles in DecompressData's format
export function compress(px: number[]): Uint8Array {
    const ops: number[] = [];
    let i = 0;
    const n = px.length;
    while (i < n) {
        const v = px[i];
        let run = 1;
        while (i + run < n && px[i + run] === v) {
            run++;
        }
        if (v === 0 && run >= 19) {
            run = Math.min(run, 0x13 + 0xff);
            ops.push(0, (run - 0x13) >> 4, (run - 0x13) & 15);
        } else if (v === 0 && run >= 3) {
            run = Math.min(run, 18);
            ops.push(6, run - 3);
        } else if (run >= 3) {
            run = Math.min(run, 18);
            ops.push(5, v, run - 3);
        } else {
            const lit = [v];
            let j = i + 1;
            while (j < n && lit.length < 3) {
                let r = 1;
                while (j + r < n && px[j + r] === px[j]) {
                    r++;
                }
                if (r >= 3) {
                    break;
                }
                lit.push(px[j]);
                j++;
            }
            ops.push([0, 1, 3, 4][lit.length], ...lit);
            run = lit.length;
        }
        i += run;
    }
    ops.push(15);
    if (ops.length & 1) {
        ops.push(0);
    }
    const out = new Uint8Array(8 + ops.length / 2);
    for (let k = 0; k < ops.length; k += 2) {
        out[8 + k / 2] = (ops[k] << 4) | ops[k + 1];
    }
    return out;
}

// a Japanese name as its characters' Shift-JIS codes (s1 << 8 | s2)
type Ref = ["sel" | "sat", number, number] | ["sjis", string] | ["cat", ...Ref[]];
type Name = number[];

// --- jp_banners.py's tables --------------------------------------------------
const CLOCK: Ref = ["sjis", "8E9E8C769383"]; // 時計塔
// (key, name, English, art: "us" the US disc's banner / "sat" / "comp")
export const AREAS: [string, Ref, string, string][] = [
    ["are", ["sel", 0x27F84, 6], "Colosseum", "us"],
    ["cat", ["sel", 0x27FC8, 8], "Catacomb", "us"],
    ["chi", ["sjis", "E08193B9"], "Abandoned Pit to the Catacomb", "us"],
    ["dai", ["sel", 0x27FA8, 6], "Royal Chapel", "us"],
    ["dre", ["sjis", "88AB96B2"], "Nightmare", "us"],
    ["lib", ["sel", 0x27FD4, 6], "Long Library", "us"],
    ["top", ["sel", 0x27F74, 12], "Castle Keep", "us"],
    ["no0", ["sel", 0x27FE8, 12], "Marble Gallery", "sat"],
    ["no2", ["sel", 0x27FB8, 14], "Olrox's Room", "sat"],
    ["nz0", ["sel", 0x27F68, 10], "Alchemy Laboratory", "sat"],
    ["prs", ["sat", 0x3D84, 12], "Cursed Prison", "sat"],
    ["no1", ["sel", 0x27FDC, 8], "Outer Wall", "comp"],
    ["no4", ["sel", 0x27F8C, 8], "Underground Caverns", "comp"],
    ["nz1", CLOCK, "Clock Tower", "comp"],
    ["gdn", ["sat", 0x3D94, 8], "Underground Garden", "comp"],
    ["rno0", ["sel", 0x27F58, 12], "Black Marble Gallery", "comp"],
    ["rno1", ["sel", 0x27F4C, 10], "Reverse Outer Wall", "comp"],
    ["rlib", ["sel", 0x27F40, 10], "Forbidden Library", "comp"],
    ["rcat", ["sel", 0x27F34, 8], "Floating Catacombs", "comp"],
    ["rno2", ["sel", 0x27F28, 8], "Death Wing's Lair", "comp"],
    ["rchi", ["sel", 0x27F20, 4], "Reverse Mine", "comp"],
    ["rdai", ["sel", 0x27F14, 10], "Anti-Chapel", "comp"],
    ["rno4", ["sel", 0x27EF8, 8], "Reverse Caverns", "comp"],
    ["rare", ["sel", 0x27EEC, 8], "Reverse Colosseum", "comp"],
    ["rtop", ["sel", 0x27EDC, 12], "Reverse Keep", "comp"],
    ["rnz0", ["sel", 0x27ECC, 12], "Necromancy Laboratory", "comp"],
    ["rnz1", ["cat", ["sel", 0x27EDC, 4], CLOCK], "Reverse Clock Tower", "comp"],
    ["rgdn", ["sat", 0x3D78, 8], "Hell Garden", "comp"],
    ["rprs", ["sat", 0x3D6C, 8], "Soul Prison", "comp"],
];
// the US disc's Japanese banners: stage, its picture's offset in the stage
// file (config/assets.us.yaml: the one jp_banners.us_jp reads)
const US_PICS: Record<string, number> = {
    are: 0x3C10, cat: 0xBAA8, chi: 0x20D8, dai: 0x3C2C, dre: 0x1D30, lib: 0x4FC8, top: 0x3418,
};
const US_SRC: [string, Ref, string][] = [
    ["are", ["sel", 0x27F84, 6], "Colosseum"], ["cat", ["sel", 0x27FC8, 8], "Catacomb"],
    ["chi", ["sjis", "E08193B9"], "Abandoned Pit to the Catacomb"],
    ["dai", ["sel", 0x27FA8, 6], "Royal Chapel"], ["dre", ["sjis", "88AB96B2"], "Nightmare"],
    ["lib", ["sel", 0x27FD4, 6], "Long Library"], ["top", ["sel", 0x27F74, 12], "Castle Keep"],
];
const SAT_SRC: [string, number, Ref, string][] = [
    ["STAGE_16", 0x060E8FA8, ["sat", 0x3D84, 12], "Cursed Prison"],
    ["STAGE_02", 0x060EE92C, ["sel", 0x27F68, 10], "Alchemy Laboratory"],
    ["STAGE_03", 0x060F6244, ["sel", 0x27FE8, 12], "Marble Gallery"],
    ["STAGE_07", 0x060E9DBC, ["sel", 0x27F74, 12], "Castle Keep"],
    ["STAGE_10", 0x060F22C4, ["sel", 0x27FB8, 14], "Olrox's Room"],
];
const REL: Record<string, number> = {
    ...Object.fromEntries([..."ilj'"].map((c) => [c, 0.45])),
    ...Object.fromEntries([..."frt-I"].map((c) => [c, 0.62])),
    ...Object.fromEntries([..."mwMW"].map((c) => [c, 1.5])),
};
const BASE = 11;
const DRAWN: [string, string[]][] = [
    ["B", [":###:. ", ".#  .#:", ".#   #:", ".#  .#.", ".###:  ", ".#  .#:", ".#   :#", ".#   :#", ".#  .#:", ":####: "]],
    ["k", [" .:    ", "##     ", ":#     ", ":#  :#:", ":# .#. ", ":#.#.  ", ":##:   ", ":#.#.  ", ":# .#. ", "##: :#:"]],
    ["S", ["  :##:#", " :#. .#", " ##    ", " :##.  ", "  .:##.", "     :#", ".    .#", "#.   :#", "#:..:#.", ".:##:. "]],
    ["W", ["#:  :#:  :#", ":#  .#.  #.", ".#. :#: .#.", " #: ### :# ", " :#.#.#.#: ", " .###.###. ", "  ##: :##  ", "  :#   #:  ", "  .#   #.  ", "   :   :   "]],
    ["C", ["  .:##:#", " :#:  :#", ".#:    .", ":#      ", "##      ", "##      ", ":#      ", ".#:    .", " :#:  :#", "  .:##:."]],
    ["O", ["  .:#:.  ", " :#: :#: ", ".#:   :#.", ":#     #:", "##     ##", "##     ##", ":#     #:", ".#:   :#.", " :#: :#: ", "  .:#:.  "]],
    ["D", [":###:.  ", ".#  .:#.", ".#    :#", ".#    .#", ".#     #", ".#     #", ".#    .#", ".#    :#", ".#  .:#.", ":###:.  "]],
    ["H", [":#:  :#:", ".#    #.", ".#    #.", ".#    #.", ".######.", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ":#:  :#:"]],
    ["U", [":#:  :#:", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ".#    #.", ".#.  .#.", " :#..#: ", "  .##.  "]],
    ["T", ["#######", ":. # .:", "   #   ", "   #   ", "   #   ", "   #   ", "   #   ", "   #   ", "   #   ", "  :#:  "]],
    ["E", [":#####", ".#   :", ".#    ", ".#  . ", ".####.", ".#  . ", ".#    ", ".#    ", ".#   :", ":#####"]],
    ["F", [":#####", ".#   :", ".#    ", ".#  . ", ".####.", ".#  . ", ".#    ", ".#    ", ".#    ", ":#:   "]],
];

export interface JpbInputs {
    us: Read; // the US disc (ST/SEL/SEL.BIN, ST/<X>/<X>.BIN)
    saturn: Read; // the Saturn disc's root (TITLE.PRG, STAGE_xx, 0.BIN, KANJI.FON)
}

// --- the port ----------------------------------------------------------------
function comps(g: G, thr: number): [number, number][][] {
    const h = g.h;
    const w = g.w;
    const seen = new Uint8Array(h * w);
    const out: [number, number][][] = [];
    for (let y = 0; y < h; y++) {
        for (let x = 0; x < w; x++) {
            if (g.at(y, x) > thr && !seen[y * w + x]) {
                const st: [number, number][] = [[y, x]];
                const pts: [number, number][] = [];
                seen[y * w + x] = 1;
                while (st.length) {
                    const [a, b] = st.pop()!;
                    pts.push([a, b]);
                    for (const da of [-1, 0, 1]) {
                        for (const db of [-1, 0, 1]) {
                            const c = a + da;
                            const d = b + db;
                            if (c >= 0 && c < h && d >= 0 && d < w && g.at(c, d) > thr && !seen[c * w + d]) {
                                seen[c * w + d] = 1;
                                st.push([c, d]);
                            }
                        }
                    }
                }
                out.push(pts);
            }
        }
    }
    return out;
}

function cutEven(band: G, n: number): [number, number][] {
    const ink = band.colSum();
    const cm = band.colMax();
    const xs = nonzero(cm, (v) => v > 0.05);
    const x0 = xs[0];
    const x1 = xs[xs.length - 1] + 1;
    const empty = cm.map((v) => v <= 0.05);
    const cuts = [x0];
    for (let k = 1; k < n; k++) {
        const e = x0 + ((x1 - x0) * k) / n;
        const lo = Math.max(x0 + 1, Math.trunc(e - 6));
        const hi = Math.min(x1 - 1, Math.trunc(e + 7));
        let best: [[number, number], number] | null = null;
        let x = lo;
        while (x < hi) {
            if (empty[x]) {
                const a = x;
                while (x < hi && empty[x]) {
                    x++;
                }
                const key: [number, number] = [x - a, -Math.abs((a + x) / 2 - e)];
                if (best === null || key[0] > best[0][0] || (key[0] === best[0][0] && key[1] > best[0][1])) {
                    best = [key, Math.floor((a + x) / 2)];
                }
            }
            x++;
        }
        if (best === null) {
            const lo2 = Math.trunc(e - 4);
            const hi2 = Math.trunc(e + 5);
            let am = lo2;
            for (let i = lo2; i < hi2; i++) {
                if (ink[i] < ink[am]) {
                    am = i;
                }
            }
            cuts.push(am);
        } else {
            cuts.push(best[1]);
        }
    }
    cuts.push(x1);
    return Array.from({ length: n }, (_, i) => [cuts[i], cuts[i + 1]]);
}

function splitKanji(band: G, n: number): G[] {
    const slots = cutEven(band, n);
    const h = band.h;
    const w = band.w;
    const owner = new Int32Array(h * w).fill(-1);
    const slotOf = (x: number): number => {
        const i = slots.findIndex(([a, b]) => a <= x && x < b);
        return i < 0 ? n - 1 : i;
    };
    for (const pts of comps(band, 0.3)) {
        const cx = pts.reduce((s, [, b]) => s + b, 0) / pts.length;
        const k = slotOf(cx);
        for (const [y, x] of pts) {
            owner[y * w + x] = k;
        }
    }
    for (let y = 0; y < h; y++) {
        for (let x = 0; x < w; x++) {
            if (band.at(y, x) > 0 && owner[y * w + x] < 0) {
                let got = -1;
                for (let yy = Math.max(0, y - 1); yy < Math.min(h, y + 2) && got < 0; yy++) {
                    for (let xx = Math.max(0, x - 1); xx < Math.min(w, x + 2); xx++) {
                        if (owner[yy * w + xx] >= 0) {
                            got = owner[yy * w + xx];
                            break;
                        }
                    }
                }
                owner[y * w + x] = got >= 0 ? got : slotOf(x);
            }
        }
    }
    const out: G[] = [];
    for (let k = 0; k < n; k++) {
        const g = new G(h, w);
        for (let i = 0; i < h * w; i++) {
            g.d[i] = owner[i] === k ? band.d[i] : 0;
        }
        const xs = nonzero(g.colMax(), (v) => v > 0);
        out.push(xs.length ? g.sub(0, h, xs[0], xs[xs.length - 1] + 1) : g.sub(0, h, 0, 1));
    }
    return out;
}

function wordsOf(eb: G, thr = 0.15, gap = 3): [number, number][] {
    const xs = nonzero(eb.colMax(), (v) => v > thr);
    const out: [number, number][] = [[xs[0], xs[0] + 1]];
    for (const x of xs.slice(1)) {
        if (x - out[out.length - 1][1] >= gap) {
            out.push([x, x + 1]);
        } else {
            out[out.length - 1][1] = x + 1;
        }
    }
    return out;
}

const isUpper = (c: string): boolean => c !== c.toLowerCase() && c === c.toUpperCase();

function dpCut(band: G, x0: number, x1: number, text: string): [number, number][] | null {
    const ink = band.colSum();
    const rel = [...text].map((c) => REL[c] ?? (isUpper(c) ? 1.2 : 1.0));
    let rs = 0;
    for (const r of rel) {
        rs += r;
    }
    const unit = (x1 - x0) / rs;
    const exp = rel.map((r) => r * unit);
    const n = text.length;
    let D = new Map<number, number>([[x0, 0]]); // xs -> cost (keys of the current k)
    const B = new Map<string, number>();
    for (let k = 0; k < n; k++) {
        const nd = new Map<number, number>();
        for (const [xs, cst] of D) {
            const lo = Math.max(xs + 2, Math.trunc(xs + exp[k] * 0.55));
            const hi = Math.min(x1, Math.trunc(xs + exp[k] * 1.6) + 1);
            for (let xe = lo; xe <= hi; xe++) {
                if ((k === n - 1) !== (xe === x1)) {
                    continue;
                }
                const dd = (xe - xs) - exp[k];
                const c = cst + (xe < x1 ? ink[xe] : 0) * 3 + dd * dd * 0.15;
                if (c < (nd.get(xe) ?? 1e18)) {
                    nd.set(xe, c);
                    B.set((k + 1) + "," + xe, xs);
                }
            }
        }
        D = nd;
    }
    if (!D.has(x1)) {
        return null;
    }
    const cuts = [x1];
    let x = x1;
    for (let k = n; k > 0; k--) {
        x = B.get(k + "," + x)!;
        cuts.push(x);
    }
    cuts.reverse();
    return Array.from({ length: n }, (_, i) => [cuts[i], cuts[i + 1]]);
}

function lettersDp(eb: G, text: string): [string, G][] | null {
    const words = text.split(" ");
    const wr = wordsOf(eb);
    if (wr.length !== words.length) {
        return null;
    }
    const out: [string, G][] = [];
    for (let i = 0; i < words.length; i++) {
        const cs = dpCut(eb, wr[i][0], wr[i][1], words[i]);
        if (cs === null) {
            return null;
        }
        [...words[i]].forEach((ch, j) => out.push([ch, eb.sub(0, eb.h, cs[j][0], cs[j][1])]));
    }
    return out;
}

function clean(g: G): G {
    const cs = comps(g, 0.3);
    if (!cs.length) {
        return g;
    }
    const wsum = (p: [number, number][]): number => {
        let s = 0;
        for (const [a, b] of p) {
            s += g.at(a, b);
        }
        return s;
    };
    let main = cs[0];
    let mv = wsum(main);
    for (const p of cs) {
        const v = wsum(p);
        if (v > mv) {
            mv = v;
            main = p;
        }
    }
    const mx0 = Math.min(...main.map(([, b]) => b));
    const mx1 = Math.max(...main.map(([, b]) => b));
    const out = new G(g.h, g.w);
    for (const p of cs) {
        const inside = p.filter(([, b]) => mx0 <= b && b <= mx1).length / p.length;
        if (p === main || p.length >= 6 || (inside >= 0.6 && p.length >= 2)) {
            for (const [a, b] of p) {
                out.set(a, b, g.at(a, b));
            }
        }
    }
    const strong = out.d.map((v) => (v > 0 ? 1 : 0));
    for (let y = 0; y < g.h; y++) {
        for (let x = 0; x < g.w; x++) {
            const v = g.at(y, x);
            if (v > 0 && v <= 0.3 && !strong[y * g.w + x]) {
                let any = false;
                for (let yy = Math.max(0, y - 1); yy < Math.min(g.h, y + 2); yy++) {
                    for (let xx = Math.max(0, x - 1); xx < Math.min(g.w, x + 2); xx++) {
                        any ||= strong[yy * g.w + xx] === 1;
                    }
                }
                if (any) {
                    out.set(y, x, v);
                }
            }
        }
    }
    const xs = nonzero(out.colMax(), (v) => v > 0.05);
    return xs.length ? out.sub(0, out.h, xs[0], xs[xs.length - 1] + 1) : out;
}

function settle(c: string, g: G, xtop: number): G {
    const ys = nonzero(g.rowMax(), (v) => v > 0.12);
    if (!ys.length || "'-".includes(c)) {
        return g;
    }
    const dy = "gjpqy".includes(c) ? xtop - ys[0] : BASE - ys[ys.length - 1];
    const out = new G(16, g.w);
    for (let y = 0; y < 16; y++) {
        if (y - dy >= 0 && y - dy < g.h) {
            for (let x = 0; x < g.w; x++) {
                out.set(y, x, g.at(y - dy, x));
            }
        }
    }
    return out;
}

function drawn(rows: string[]): G {
    const v: Record<string, number> = { " ": 0, ".": 0.3, ":": 0.6, "#": 1.0 };
    const g = new G(16, Math.max(...rows.map((r) => r.length)));
    rows.forEach((r, y) => [...r].forEach((ch, x) => g.set(2 + y, x, v[ch])));
    return g;
}

const key = (n: Name): string => n.join(",");

export async function buildJpBanners(inp: JpbInputs): Promise<Map<string, Uint8Array>> {
    const sel = await inp.us("ST/SEL/SEL.BIN");
    const title = await inp.saturn("TITLE.PRG");
    // Shift-JIS codes of a name (jp_banners.jp, its cp932 text)
    const jp = (ref: Ref): Name => {
        if (ref[0] === "cat") {
            return (ref.slice(1) as Ref[]).flatMap(jp);
        }
        let b: Uint8Array;
        if (ref[0] === "sjis") {
            b = Uint8Array.from(ref[1].match(/../g)!.map((h) => parseInt(h, 16)));
        } else {
            const d = ref[0] === "sel" ? sel : title;
            b = d.subarray(ref[1], ref[1] + ref[2]);
        }
        const out: Name = [];
        for (let i = 0; i < b.length; i += 2) {
            check(b[i] >= 0x81, "a name not in two-byte Shift-JIS");
            out.push((b[i] << 8) | b[i + 1]);
        }
        return out;
    };
    const usPics = new Map<string, G>();
    const usJp = async (st: string): Promise<G> => {
        const got = usPics.get(st);
        if (got) {
            return got;
        }
        const S = st.toUpperCase();
        const px = decompress(await inp.us(`ST/${S}/${S}.BIN`), US_PICS[st]);
        const a = new G(128, 128, Float64Array.from(px, (v) => (v * 16) / 240));
        let r: G;
        if (st !== "chi") {
            r = a.sub(0, 40);
        } else {
            const top = a.sub(0, 40);
            const bot = a.sub(40, 80);
            const e = top.sub(22, 38).colMax().map((v) => v > 0.05);
            let x = 127;
            while (x > 0 && !e[x]) {
                x--;
            }
            while (x > 0 && e[x]) {
                x--;
            }
            while (x > 0 && !e[x - 1]) {
                x--;
            }
            const b0 = nonzero(bot.sub(22, 38).colMax(), (v) => v > 0.05)[0];
            let eng = hstack([top.sub(22, 38, 0, x), new G(16, 4), bot.sub(22, 38, b0)]);
            const ink = (b: G): G => {
                const xs = nonzero(b.colMax(), (v) => v > 0.05);
                return b.sub(0, b.h, xs[0], xs[xs.length - 1] + 1);
            };
            const kan = hstack([ink(top.sub(0, 20)), new G(20, 2), ink(bot.sub(0, 20))]);
            eng = ink(eng);
            const w = Math.min(250, Math.max(eng.w, kan.w) + 10);
            r = new G(40, w);
            r.put(kan, 0, Math.floor((w - kan.w) / 2));
            r.put(eng, 22, Math.floor((w - eng.w) / 2));
            for (let xx = 2; xx < w - 2; xx++) {
                r.set(21, xx, 176 / 240);
            }
        }
        usPics.set(st, r);
        return r;
    };

    // --- jp_banners.Font ---
    const kanji = new Map<number, G>();
    const eng = new Map<string, G>();
    const line = new Map<string, G>();
    for (const [st, ref, en] of US_SRC) {
        const a = await usJp(st);
        const band = a.sub(3, 20);
        const kj = jp(ref);
        const gs = splitKanji(band, kj.length);
        kj.forEach((ch, i) => {
            if (!kanji.has(ch)) {
                kanji.set(ch, gs[i]);
            }
        });
        for (const [ch, g] of lettersDp(a.sub(22, 38), en) ?? []) {
            if (!eng.has(ch)) {
                eng.set(ch, g);
            }
        }
    }
    const zero = await inp.saturn("0.BIN");
    for (const [name, bank, ref, en] of SAT_SRC) {
        const st = new SaturnStage(await inp.saturn(name + ".PRG"), await inp.saturn(name + ".CHR"), zero);
        const halves = [0, 1].map((i) => {
            const [w, h, rows] = st.image(bank, i);
            return new G(h, w, Float64Array.from(rows.flat(), (v) => v / 15));
        });
        const a = hstack(halves);
        let rule = 0;
        let best = -1;
        for (let y = 0; y < Math.min(44, a.h); y++) {
            let c = 0;
            for (let x = 0; x < a.w; x++) {
                c += a.at(y, x) > 0.3 ? 1 : 0;
            }
            if (c > best) {
                best = c;
                rule = y;
            }
        }
        const kb = a.sub(0, rule - 1);
        const kj = jp(ref);
        {
            const ys = nonzero(kb.rowMax(), (v) => v > 0.05);
            const xs = nonzero(kb.colMax(), (v) => v > 0.05);
            line.set(key(kj), kb.sub(ys[0], ys[ys.length - 1] + 1, xs[0], xs[xs.length - 1] + 1));
        }
        const gs = splitKanji(kb, kj.length);
        kj.forEach((ch, i) => {
            const g = gs[i];
            const ys = nonzero(g.rowMax(), (v) => v > 0.05);
            if (!kanji.has(ch)) {
                kanji.set(ch, resize(g.sub(ys[0], ys[ys.length - 1] + 1), 15));
            }
        });
        let eb = a.sub(rule + 2, a.h);
        const top = nonzero(eb.rowMax(), (v) => v > 0.2)[0];
        eb = eb.sub(Math.max(0, top - 2), eb.h);
        eb = eb.sub(0, 16);
        for (const [ch, g] of lettersDp(eb, en) ?? []) {
            if (!eng.has(ch)) {
                eng.set(ch, g);
            }
        }
    }
    for (const c of [...eng.keys()]) {
        eng.set(c, clean(eng.get(c)!));
    }
    const xtop = nonzero(eng.get("o")!.rowMax(), (v) => v > 0.12)[0];
    const made = new Map<string, G>();
    const y0 = eng.get("y");
    if (y0 !== undefined) {
        const y = settle("y", y0, xtop);
        const v = y.copy();
        for (let r = 12; r < v.h; r++) {
            for (let x = 0; x < v.w; x++) {
                v.set(r, x, 0);
            }
        }
        const xs = nonzero(v.colMax(), (q) => q > 0.05);
        const vv = v.sub(0, v.h, xs[0], xs[xs.length - 1] + 1);
        made.set("v", vv);
        const w = vv.w;
        const a = hstack([vv, new G(16, w - 3)]);
        const b = hstack([new G(16, w - 3), vv]);
        const ww = new G(a.h, a.w);
        for (let i = 0; i < ww.d.length; i++) {
            ww.d[i] = Math.max(a.d[i], b.d[i]);
        }
        made.set("w", ww);
    }
    const dash = new G(16, 5);
    for (let x = 1; x < 4; x++) {
        dash.set(8, x, 0.85);
    }
    made.set("-", dash);
    for (const [c, rows] of DRAWN) {
        made.set(c, drawn(rows));
    }
    for (const c of [...eng.keys()]) {
        eng.set(c, settle(c, eng.get(c)!, xtop));
    }
    const drawnSet = new Set(DRAWN.map(([c]) => c));
    for (const [c, g0] of made) {
        const g = settle(c, clean(g0), xtop);
        if (drawnSet.has(c) || !eng.has(c)) {
            eng.set(c, g);
        }
    }
    const fon = await inp.saturn("KANJI.FON");
    // KANJI.FON (16x16 1-bit, JIS order) smoothed to 15 rows, slanted
    const fonGlyph = (ch: number): G => {
        const s1 = ch >> 8;
        const s2 = ch & 255;
        let j1: number;
        let j2: number;
        if (s2 < 0x9f) {
            j1 = (s1 <= 0x9f ? s1 - 0x70 : s1 - 0xb0) * 2 - 1;
            j2 = s2 - 0x1f - (s2 >= 0x80 ? 1 : 0);
        } else {
            j1 = (s1 <= 0x9f ? s1 - 0x70 : s1 - 0xb0) * 2;
            j2 = s2 - 0x7e;
        }
        const i = (j1 - 0x21) * 94 + (j2 - 0x21);
        const b = fon.subarray(i * 32, (i + 1) * 32);
        const sl = new G(48, 52);
        for (let y = 0; y < 48; y++) {
            const dx = pyRound(((47 - y) * 3) / 47);
            const by = Math.floor(y / 3);
            for (let x = 0; x < 48; x++) {
                const bx = Math.floor(x / 3);
                sl.set(y, dx + x, (b[by * 2 + (bx >> 3)] >> (7 - (bx % 8))) & 1);
            }
        }
        return resize(sl, 15);
    };
    const banner = (kj: Name, en: string): G => {
        let kl: G;
        const ln = line.get(key(kj));
        if (ln) {
            kl = resize(ln, 15);
        } else {
            const gs = kj.map((ch) => kanji.get(ch) ?? fonGlyph(ch));
            kl = new G(15, gs.reduce((s, g) => s + g.w, 0) + gs.length - 1);
            let x = 0;
            for (const g of gs) {
                kl.maxInto(g.sub(0, 15), 0, x);
                x += g.w + 1;
            }
        }
        const parts: G[] = [];
        for (const ch of en) {
            if (ch === " ") {
                parts.push(new G(16, 4));
            } else if (eng.has(ch)) {
                const g = eng.get(ch)!.sub(0, 16);
                const p = new G(16, g.w);
                p.put(g, 0, 0);
                parts.push(p);
            } else {
                throw new Error("jp_banners: no letter " + ch + " (" + en + ")");
            }
        }
        const el = hstack(parts.flatMap((g, i) => (i === 0 ? [g] : [new G(16, 1), g])));
        check(el.w <= 240 && kl.w <= 240, en + " is over 240 px wide");
        const img = new G(40, 256);
        const put = (a: G, y: number): void => img.maxInto(a, y, 128 - Math.floor(a.w / 2));
        put(kl, 4);
        put(el, 22);
        const rw = Math.min(244, Math.max(kl.w, el.w) + 8);
        for (let x = 128 - Math.floor(rw / 2); x < 128 - Math.floor(rw / 2) + rw; x++) {
            img.set(21, x, 176 / 240);
        }
        return img;
    };

    const out = new Map<string, Uint8Array>();
    for (const [k, ref, en, art] of AREAS) {
        let img: G;
        if (art === "us") {
            const a0 = await usJp(k);
            const xs = nonzero(a0.colMax(), (v) => v > 0);
            img = new G(40, 256);
            const w = xs[xs.length - 1] - xs[0] + 1;
            img.put(a0.sub(0, 40, xs[0], xs[xs.length - 1] + 1), 0, 128 - Math.floor(w / 2));
        } else {
            img = banner(jp(ref), en);
        }
        // jp_banners.page: the left half rows 0-39, the right 64-103
        const px = new Array<number>(128 * 128).fill(0);
        for (let y = 0; y < 40; y++) {
            for (let x = 0; x < 256; x++) {
                const v = img.at(y, x) * 15;
                // np.rint: halves to even
                const q = Math.min(15, Math.max(0, pyRound(v)));
                px[(x < 128 ? y : 64 + y) * 128 + (x & 127)] = q;
            }
        }
        out.set("jpb:" + k, compress(px));
    }
    return out;
}
