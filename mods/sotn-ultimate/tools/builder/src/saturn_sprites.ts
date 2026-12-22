// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn stage sprites -> PSX sprite banks: a byte-exact port of
// mods/sotn-ultimate/tools/saturn_sprites.py (see its header for both formats). A Saturn
// stage PRG's entity entries point to {images, palettes, 0xFFFF, 0xFFFF}
// sprite banks; the images' 4bpp pixels follow one another in the stage's
// .CHR. PsxSpriteSheet narrows them to PSX proportions (4 of every 5
// columns), packs them into 128x128 quadrants of the stage sprite pages and
// builds the PSX frames' parts.
//
// The Python keeps its tuning tables as module globals (BLEED_BANKS,
// STP_BANKS, TRIM_BANKS, ...) that every sheet shares and the stage scripts
// mutate; here they are a SpriteState, shared by the sheets of one stage
// (pass the same one to all of them; a fresh one per stage).
import { roundHalfEven } from "./dsp.ts";
import { narrow } from "./sprite_narrow.ts";

// u8 width/2, u8 height/2 per image -> (w, h, CHR offset)
type ImageRec = [number, number, number];
// one Saturn frame part: u16 attr, s16 x, s16 y (the image's centre), s16 image
export type SaturnPart = [number, number, number, number];
// the Python's (bank, image, flip, narrowed width or None)
export type PlaceKey = [number, number, number, number | null];
// (quadrant index, u, v, w, h)
export type Placement = [number, number, number, number, number];
export type Rows = number[][];

// a PSX sprite part, as sprite_banks.json takes it (keys in this order)
export interface PsxPart {
    flags: number;
    x: number;
    y: number;
    width: number;
    height: number;
    clut: number;
    tileset: number;
    left: number;
    top: number;
    right: number;
    bottom: number;
}

const be16 = (d: Uint8Array, o: number): number => (d[o] << 8) | d[o + 1];
const bes16 = (d: Uint8Array, o: number): number => (be16(d, o) << 16) >> 16;
const be32 = (d: Uint8Array, o: number): number => ((d[o] << 24) | (d[o + 1] << 16) | (d[o + 2] << 8) | d[o + 3]) >>> 0;

// Python list indexing (negative counts from the end)
function at<T>(a: T[], i: number): T {
    const v = a[i < 0 ? a.length + i : i];
    if (v === undefined) {
        throw new Error("index " + i + " out of range");
    }
    return v;
}

// Python's a % n (the sign of n)
const pyMod = (a: number, n: number): number => ((a % n) + n) % n;

const k3 = (bank: number, img: number, flip: number): string => bank + "," + img + "," + flip;
const k4 = (k: PlaceKey): string => k[0] + "," + k[1] + "," + k[2] + "," + k[3];

export class SaturnStage {
    prg: Uint8Array;
    chr: Uint8Array;
    zero: Uint8Array;
    base: number;
    zbase: number;
    // bank address -> (images, palettes address), in the order first referenced
    banks: Map<number, [ImageRec[], number]>;
    private images: Map<string, [number, number, Rows]>;

    // prg/chr: STAGE_xx.PRG / .CHR, zero: 0.BIN (loaded at 0x06004080)
    constructor(prg: Uint8Array, chr: Uint8Array, zero: Uint8Array, base: number = 0x060dc000) {
        this.prg = prg;
        this.chr = chr;
        this.zero = zero;
        this.base = base;
        this.zbase = 0x06004080;
        this.images = new Map();
        this.banks = this.walkBanks();
    }

    res(a: number): [Uint8Array, number] | null {
        if (this.base <= a && a < this.base + this.prg.length) {
            return [this.prg, a - this.base];
        }
        if (this.zbase <= a && a < this.zbase + this.zero.length) {
            return [this.zero, a - this.zbase];
        }
        return null;
    }

    private at(a: number): [Uint8Array, number] {
        const r = this.res(a);
        if (r === null) {
            throw new Error("address 0x" + a.toString(16) + " outside the PRG and 0.BIN");
        }
        return r;
    }

    u32(a: number): number {
        const [d, o] = this.at(a);
        return be32(d, o);
    }

    private walkBanks(): Map<number, [ImageRec[], number]> {
        const tab = this.u32(this.base + 4);
        let cursor = 0;
        const seen = new Set<number>();
        const banks = new Map<number, [ImageRec[], number]>();
        for (let i = 0; i < 256; i++) {
            const a = this.u32(tab + i * 4);
            const r = this.res(a);
            if (r === null) {
                break;
            }
            const [d, o] = r;
            const ia = be32(d, o);
            const pa = be32(d, o + 4);
            const al = be16(d, o + 8);
            const fl = be16(d, o + 10);
            if (al !== 0xffff || fl !== 0xffff || this.res(ia) === null || this.res(pa) === null ||
                    seen.has(ia)) {
                continue;
            }
            seen.add(ia);
            const [idd, io] = this.at(ia);
            const recs: ImageRec[] = [];
            for (let k = 0; k < 512; k++) {
                const w = idd[io + k * 4];
                const h = idd[io + k * 4 + 1];
                if (w === 0 || h === 0) {
                    break;
                }
                recs.push([w * 2, h * 2, cursor]);
                cursor += Math.ceil((w * h * 2) / 0x20) * 0x20;
            }
            banks.set(a, [recs, pa]);
        }
        return banks;
    }

    private bank(bank: number): [ImageRec[], number] {
        const b = this.banks.get(bank);
        if (b === undefined) {
            throw new Error("no sprite bank 0x" + bank.toString(16));
        }
        return b;
    }

    // the bank's 16-colour RGB555 palettes (count & 0xFF of them, at least 1)
    palettes(bank: number): number[][] {
        const [d, o] = this.at(this.bank(bank)[1]);
        const n = be16(d, o) & 0xff;
        const out: number[][] = [];
        for (let k = 0; k < Math.max(n, 1); k++) {
            const pal: number[] = [];
            for (let j = 0; j < 16; j++) {
                pal.push(be16(d, o + 2 + 32 * k + 2 * j));
            }
            out.push(pal);
        }
        return out;
    }

    // (w, h, rows of colour indices); the rows are shared: don't modify them
    image(bank: number, img: number): [number, number, Rows] {
        const key = bank + "," + img;
        const hit = this.images.get(key);
        if (hit !== undefined) {
            return hit;
        }
        const [w, h, off] = at(this.bank(bank)[0], img);
        const data = this.chr.subarray(off, off + ((w * h) >> 1));
        const px: number[] = [];
        for (const b of data) {
            px.push(b >> 4, b & 15);
        }
        const rows: Rows = [];
        for (let y = 0; y < h; y++) {
            rows.push(px.slice(y * w, (y + 1) * w));
        }
        const r: [number, number, Rows] = [w, h, rows];
        this.images.set(key, r);
        return r;
    }

    // frame i of a frame table: its parts {attr, x, y, image}
    frame(frames: number, i: number): SaturnPart[] {
        const [d, o] = this.at(this.u32(frames + 4 * i));
        const n = be16(d, o) >> 8;
        const out: SaturnPart[] = [];
        for (let k = 0; k < n; k++) {
            const p = o + 4 + 8 * k;
            out.push([be16(d, p), bes16(d, p + 2), bes16(d, p + 4), bes16(d, p + 6)]);
        }
        return out;
    }
}

export const QUAD_EDGE = 127; // usable columns/rows of a 128x128 quadrant (see alloc)

// saturn_sprites.py's module globals (see their comments there)
export class SpriteState {
    // banks of rotating entities: border columns repeating the edges parts meet
    bleedBanks: Set<number>;
    // (bank, image, flip) -> bits, 1 left, 2 right, 4 top, 8 bottom
    bleed: Map<string, number>;
    // (bank, image, flip) -> the widest narrowed width any frame asks for
    nwMax: Map<string, number>;
    bleedRows: boolean;
    // banks whose palette blocks set the STP bit on every colour
    stpBanks: Set<number>;
    // banks packed trimmed to their content -> images kept whole
    trimBanks: Map<number, Set<number>>;
    // placed key -> (dx, dy) of the stored content in the full image
    trim: Map<string, [number, number]>;
    // (bank, image) -> the Saturn columns kept, left to right (COLUMN_KEEP)
    columnKeep: Map<string, number[]>;
    // per width (saturn_sprites.py COLUMN_KEEP as {nw: columns}): the
    // image's columns where a frame narrows it to that many
    columnKeepW: Map<string, Map<number, number[]>>;
    // (bank, image) -> pixel touch-ups after the columns (PIXEL_FIX):
    // [y, x, [source y, source x] or null = transparent]
    pixelFix: Map<string, [number, number, [number, number] | null][]>;
    // banks whose images get a transparent 1-px border all round (PAD_BANKS)
    padBanks: Set<number>;
    // least-loss columns (COLUMN_PICK): whole banks, and (bank, image) keys
    columnPickBanks: Set<number>;
    columnPickImages: Set<string>;
    // (bank, image) -> [base image, x shift]: the base's columns (COLUMN_SAME)
    columnSame: Map<string, [number, number]>;
    // (bank, image) -> PSX x added to its parts, mirrored parts the other way (PART_DX)
    partDx: Map<string, number>;
    // single images with the border all round (PAD_IMAGES): (bank, image)
    padImages: Set<string>;
    // bleedBanks images with a transparent pixel outside their border columns
    // too (GUARD_BANKS): banks, (bank, image) keys
    guardBanks: Set<number>;
    guardImages: Set<string>;
    // narrowed by shape (SHAPE_BANKS: sprite_narrow): banks, (bank, image) keys
    shapeBanks: Set<number>;
    shapeImages: Set<string>;
    // least-loss counting rare colours (RARE_PICK): banks, (bank, image) keys
    rarePickBanks: Set<number>;
    rarePickImages: Set<string>;
    // (bank, Saturn frame index, image) -> PSX x added in that frame (FRAME_DX)
    frameDx: Map<string, number>;
    // banks whose touching parts are lined up after narrowing (JOIN_BANKS)
    joinBanks: Set<number>;
    // (bank, image) left to the even sampling in a shape bank (EVEN_IMAGES)
    evenImages: Set<string>;
    // (bank, image, nw) -> sprite_narrow's result (_SHAPE_CACHE)
    shapeCache: Map<string, [Rows, number[][]]>;

    constructor() {
        this.bleedBanks = new Set();
        this.bleed = new Map();
        this.nwMax = new Map();
        this.bleedRows = false;
        this.stpBanks = new Set();
        this.trimBanks = new Map();
        this.trim = new Map();
        this.columnKeep = new Map();
        this.columnKeepW = new Map();
        this.pixelFix = new Map();
        this.padBanks = new Set();
        this.columnPickBanks = new Set();
        this.columnPickImages = new Set();
        this.columnSame = new Map();
        this.partDx = new Map();
        this.padImages = new Set();
        this.guardBanks = new Set();
        this.guardImages = new Set();
        this.shapeBanks = new Set();
        this.shapeImages = new Set();
        this.rarePickBanks = new Set();
        this.rarePickImages = new Set();
        this.frameDx = new Map();
        this.joinBanks = new Set();
        this.evenImages = new Set();
        this.shapeCache = new Map();
    }

    trimmed(bank: number, img: number): boolean {
        const keep = this.trimBanks.get(bank);
        return keep !== undefined && !keep.has(img);
    }
}

const k2 = (bank: number, img: number): string => bank + "," + img;

// saturn_sprites.least_loss_columns: the nw of w source columns to keep, the
// drops spread as evenly as the default's (within one), each where the
// column is most like a neighbour; null when none fits
// rare (RARE_PICK): a pixel of a colour the image has few of (at most
// max(4, its pixels / 200)) weighs 1000, and an all-clear column loses nothing
export function leastLossColumns(rows: Rows, w: number, nw: number, rare: boolean = false): number[] | null {
    const drops = w - nw;
    if (drops <= 0 || nw <= 0) {
        return null;
    }
    const wt = new Map<number, number>();
    let edge = rows.length;
    if (rare) {
        const cnt = new Map<number, number>();
        let total = 0;
        for (const r of rows) {
            for (const v of r) {
                if (v) {
                    cnt.set(v, (cnt.get(v) ?? 0) + 1);
                    total++;
                }
            }
        }
        const lim = Math.max(4, Math.floor(total / 200));
        for (const [v, n] of cnt) {
            if (n <= lim) {
                wt.set(v, 1000);
            }
        }
        edge = rows.length * 1000;
    }
    const diff = (a: number, b: number): number =>
        rows.reduce((n, r) => n + (r[a] !== r[b] ? wt.get(r[a]) ?? 1 : 0), 0);
    let loss: number[] = [];
    for (let c = 0; c < w; c++) {
        loss.push(Math.min(c > 0 ? diff(c, c - 1) : edge, c < w - 1 ? diff(c, c + 1) : edge));
    }
    if (rare) {
        loss = loss.map((v, c) => (rows.some((r) => r[c]) ? v : 0));
    }
    const INF = 1 << 30;
    const best: number[][] = [];
    const back: (number | null)[][] = [];
    for (let c = 0; c <= w; c++) {
        best.push(new Array(drops + 1).fill(INF));
        back.push(new Array(drops + 1).fill(null));
    }
    best[0][0] = 0;
    for (let c = 0; c < w; c++) {
        for (let k = 0; k <= drops; k++) {
            const v = best[c][k];
            if (v >= INF) {
                continue;
            }
            for (const d of [0, 1]) {
                const kk = k + d;
                if (kk > drops || Math.abs(kk - ((c + 1) * drops) / w) > 1) {
                    continue;
                }
                const nv = v + (d ? loss[c] : 0);
                if (nv < best[c + 1][kk]) {
                    best[c + 1][kk] = nv;
                    back[c + 1][kk] = d;
                }
            }
        }
    }
    if (best[w][drops] >= INF) {
        return null;
    }
    const keep: number[] = [];
    let k = drops;
    for (let c = w; c > 0; c--) {
        const d = back[c][k] as number;
        if (!d) {
            keep.push(c - 1);
        }
        k -= d;
    }
    return keep.reverse();
}

// the image's rows, and its stacked layers' moved into its columns (_group_rows)
function groupRows(stage: SaturnStage, st: SpriteState, bank: number, img: number): Rows {
    const [w, , rows] = stage.image(bank, img);
    const out: Rows = rows.map((r) => r.slice());
    for (const [key, [base, sh]] of st.columnSame) {
        const [b, i] = key.split(",").map(Number);
        if (b === bank && base === img) {
            const lr = stage.image(bank, i)[2];
            for (const r of lr) {
                const row: number[] = [];
                for (let c = 0; c < w; c++) {
                    row.push(c - sh >= 0 && c - sh < r.length ? r[c - sh] : 0);
                }
                out.push(row);
            }
        }
    }
    return out;
}

// rows -> (rows cut to their content's bounding box, dx, dy)
export function trimRows(rows: Rows): [Rows, number, number] {
    const ys: number[] = [];
    rows.forEach((r, y) => {
        if (r.some((v) => v !== 0)) {
            ys.push(y);
        }
    });
    if (ys.length === 0) {
        return [[rows[0].slice(0, 1)], 0, 0];
    }
    const xs: number[] = [];
    for (let x = 0; x < rows[0].length; x++) {
        if (rows.some((r) => r[x])) {
            xs.push(x);
        }
    }
    const x0 = xs[0];
    const x1 = xs[xs.length - 1] + 1;
    const y0 = ys[0];
    const y1 = ys[ys.length - 1] + 1;
    return [rows.slice(y0, y1).map((r) => r.slice(x0, x1)), x0, y0];
}

function sameClut(a: number[], b: number[]): boolean {
    return a.length === b.length && a.every((v, i) => v === b[i]);
}

// Packs converted sprites into 128x128 quadrants and builds PSX frames.
export class PsxSpriteSheet {
    quadrants: [number, number][]; // [(tpage, q)], filled in order
    pages: Uint8Array[]; // 128x128 colour indices per quadrant
    skylines: Map<number, number[]>; // quadrant -> filled height per column
    requests: PlaceKey[]; // placed keys, in request order
    clutBase: number;
    // converted palettes, in clut order (may be shared by several sheets)
    cluts: number[][];
    placed: Map<string, Placement>; // key -> (quad, u, v, w, h)
    blocks: Map<number, number>; // bank -> first clut of its palettes
    state: SpriteState;

    constructor(quadrants: [number, number][], clutBase: number, cluts: number[][] | null, state: SpriteState) {
        this.quadrants = quadrants.map((q) => [q[0], q[1]] as [number, number]);
        this.pages = this.quadrants.map(() => new Uint8Array(128 * 128));
        this.skylines = new Map();
        this.requests = [];
        this.clutBase = clutBase;
        this.cluts = cluts === null ? [] : cluts;
        this.placed = new Map();
        this.blocks = new Map();
        this.state = state;
    }

    private clut(colours: number[], semi: boolean = false): number {
        // bit 15 (STP) marks the texels a semi-transparent primitive blends;
        // opaque sprites only need it on black (0 would be transparent)
        const pal = colours.map((c, j) => (j === 0 || !c ? 0 : semi ? (c | 0x8000) : (c & 0x7fff) || 0x8000));
        let i = this.cluts.findIndex((p) => sameClut(p, pal));
        if (i < 0) {
            this.cluts.push(pal);
            i = this.cluts.length - 1;
        }
        return this.clutBase + i;
    }

    // narrowed to PSX proportions (to nw columns, sampled at their centres; a
    // column sampled transparent takes the content of the source columns it
    // covers), stored flipped (flip 2 left-right, 1 top-bottom)
    static pixels(stage: SaturnStage, bank: number, img: number, flip: number, nw: number | null = null,
                  st: SpriteState | null = null): Rows {
        let rows = PsxSpriteSheet.narrowed(stage, bank, img, nw, st)[0];
        if (flip & 2) {
            rows = rows.map((r) => r.slice().reverse());
        }
        if (flip & 1) {
            rows = rows.slice().reverse();
        }
        return rows;
    }

    // saturn_sprites._narrowed: the image narrowed to nw columns, before
    // flips; per row, the source column of each kept column
    static narrowed(stage: SaturnStage, bank: number, img: number, nw: number | null = null,
                    st: SpriteState | null = null): [Rows, number[][]] {
        const [w, , src] = stage.image(bank, img);
        const n = nw === null ? Math.max(1, Math.floor((w * 4) / 5)) : nw;
        // hand-picked (COLUMN_KEEP), stacked on a base (COLUMN_SAME) or
        // least-loss (COLUMN_PICK) columns, where the frame asks for as many
        let keep: number[] | null = null;
        if (st) {
            const same = st.columnSame.get(k2(bank, img));
            const [base, sh] = same ?? [img, 0];
            keep = st.columnKeepW.get(k2(bank, base))?.get(n) ?? st.columnKeep.get(k2(bank, base)) ?? null;
            if (keep === null && (st.columnPickBanks.has(bank) || st.columnPickImages.has(k2(bank, base)))) {
                keep = leastLossColumns(groupRows(stage, st, bank, base), stage.image(bank, base)[0], n,
                                        st.rarePickBanks.has(bank) || st.rarePickImages.has(k2(bank, base)));
            }
            if (keep !== null && sh) {
                keep = keep.map((c) => c - sh);
            }
        }
        let rows: Rows;
        let cols: number[][];
        if (keep !== null && keep.length === n) {
            const kept = keep;
            rows = src.map((r) => kept.map((c) => (c >= 0 && c < w ? r[c] : 0)));
            cols = rows.map(() => kept.slice());
        } else if (keep === null && st !== null &&
                   (st.shapeBanks.has(bank) || st.shapeImages.has(k2(bank, img))) &&
                   !st.evenImages.has(k2(bank, img))) {
            // by shape (SHAPE_BANKS: sprite_narrow), lum per palette index
            const key = bank + "," + img + "," + n;
            let made = st.shapeCache.get(key);
            if (made === undefined) {
                const lum = new Map<number, number>();
                stage.palettes(bank)[0].forEach((c, k) => lum.set(k, (c & 31) + ((c >> 5) & 31) + ((c >> 10) & 31)));
                made = narrow(src, n, lum);
                st.shapeCache.set(key, made);
            }
            rows = made[0].map((r) => r.slice());
            cols = made[1];
        } else {
            const spans: [number, number, number][] = [];
            for (let x = 0; x < n; x++) {
                const a0 = Math.floor((x * w) / n);
                spans.push([a0, Math.max(a0 + 1, Math.ceil(((x + 1) * w) / n)),
                            Math.floor(((2 * x + 1) * w) / (2 * n))]);
            }
            rows = src.map((r) => spans.map(([a1, b1, c]) => {
                if (r[c]) {
                    return r[c];
                }
                for (let k = a1; k < Math.min(b1, r.length); k++) {
                    if (r[k]) {
                        return r[k];
                    }
                }
                return 0;
            }));
            return [rows, rows.map(() => spans.map(([, , c]) => c))];
        }
        for (const [y, x, sp] of st?.pixelFix.get(k2(bank, img)) ?? []) {
            rows[y][x] = sp === null ? 0 : src[sp[0]][sp[1]];
        }
        return [rows, cols];
    }

    // (first usable column, columns, rows) of a quadrant: a tpage's right /
    // lower quadrants keep their last column / row free (u/v + 128 wraps),
    // its left ones their column 0 (a right-facing part reads from u - 1)
    private limits(q: number): [number, number, number] {
        const quad = this.quadrants[q][1];
        return [quad & 1 ? 0 : 1, quad & 1 ? QUAD_EDGE : 128, quad & 2 ? QUAD_EDGE : 128];
    }

    // skyline packing: where the image's top would be lowest, in the first
    // quadrant it fits
    private alloc(w: number, h: number): [number, number, number] {
        for (let q = 0; q < this.pages.length; q++) {
            const [x0, lw, lh] = this.limits(q);
            let sky = this.skylines.get(q);
            if (sky === undefined) {
                sky = new Array(128).fill(0);
                this.skylines.set(q, sky);
            }
            let best: [number, number] | null = null;
            for (let x = x0; x < lw - w + 1; x++) {
                let y = sky[x];
                for (let i = x + 1; i < x + w; i++) {
                    y = Math.max(y, sky[i]);
                }
                if (y + h <= lh && (best === null || y < best[0])) {
                    best = [y, x];
                }
            }
            if (best !== null) {
                const [y, x] = best;
                for (let i = x; i < x + w; i++) {
                    sky[i] = y + h;
                }
                return [q, x, y];
            }
        }
        throw new Error("sprite quadrants full");
    }

    private place(stage: SaturnStage, bank: number, img: number, flip: number = 0, nw: number | null = null): Placement {
        const st = this.state;
        if (nw !== null) {
            nw = Math.max(nw, st.nwMax.get(k3(bank, img, flip)) ?? nw);
        }
        const key: PlaceKey = [bank, img, flip, nw];
        const ks = k4(key);
        const bleed = st.bleed.get(k3(bank, img, flip)) ?? 0;
        const hit = this.placed.get(ks);
        if (hit !== undefined) {
            return hit;
        }
        let rows = PsxSpriteSheet.pixels(stage, bank, img, flip, nw, st);
        if (st.trimmed(bank, img)) {
            const [r, dx, dy] = trimRows(rows);
            rows = r;
            st.trim.set(ks, [dx, dy]);
        }
        const w = rows[0].length;
        const h = rows.length;
        // rows above and below (bleedRows) and a border column on each side
        // for the rotating banks' images
        // (PAD_BANKS: a transparent border all round)
        const pad = st.padBanks.has(bank) || st.padImages.has(k2(bank, img));
        const vb = st.bleedRows && st.bleedBanks.has(bank) ? 2 : pad ? 1 : 0;
        const hb = st.bleedBanks.has(bank) || pad ? 1 : 0;
        const gd = st.guardBanks.has(bank) || st.guardImages.has(k2(bank, img)) ? 1 : 0;
        let [q, x, y] = this.alloc(w + 2 * (hb + gd), h + 2 * Math.max(vb, gd));
        x += hb + gd;
        y += Math.max(vb, gd);
        const page = this.pages[q];
        const put = (yy: number, xx: number, v: number): void => {
            // Python list indexing: -1 is the last column / row
            page[(yy < 0 ? yy + 128 : yy) * 128 + (xx < 0 ? xx + 128 : xx)] = v;
        };
        if (vb && bleed & 4) {
            rows[0].forEach((v, i) => put(y - 1, x + i, v));
        }
        if (vb && bleed & 8) {
            rows[h - 1].forEach((v, i) => put(y + h, x + i, v));
        }
        rows.forEach((r, yy) => {
            r.forEach((v, i) => put(y + yy, x + i, v));
            // the edge column copied into the part's border (bleed)
            if (bleed & 1) {
                put(y + yy, x - 1, r[0]);
            }
            if (bleed & 2) {
                put(y + yy, x + w, r[w - 1]);
            }
        });
        const p: Placement = [q, x, y, w, h];
        this.placed.set(ks, p);
        this.requests.push(key);
        return p;
    }

    // Places the given images (keys from another sheet's requests) tallest
    // first, which packs far tighter than placing them as frames ask. Throws
    // "sprite quadrants full" (the Python's AssertionError) when they don't fit.
    prepack(stage: SaturnStage, keys: PlaceKey[]): void {
        const sized: [number, number, PlaceKey][] = [];
        for (const key of keys) {
            let rows = PsxSpriteSheet.pixels(stage, key[0], key[1], key[2], key[3], this.state);
            if (this.state.trimmed(key[0], key[1])) {
                rows = trimRows(rows)[0];
            }
            sized.push([rows.length, rows[0].length, key]);
        }
        // a stable sort, as Python's sorted()
        sized.sort((a, b) => b[0] - a[0] || b[1] - a[1]);
        for (const [, , key] of sized) {
            this.place(stage, key[0], key[1], key[2], key[3]);
        }
    }

    // Reserves all of a bank's palettes, in the Saturn's order, as consecutive
    // cluts (its parts use base + the Saturn palette index). Returns the base.
    paletteBlock(stage: SaturnStage, bank: number): number {
        const b = this.blocks.get(bank);
        if (b !== undefined) {
            return b;
        }
        this.blocks.set(bank, this.clutBase + this.cluts.length);
        for (const colours of stage.palettes(bank)) {
            const stp = this.state.stpBanks.has(bank) ? 0x8000 : 0;
            this.cluts.push(colours.map((c, j) => (j === 0 || !c ? 0 : ((c & 0x7fff) | stp) || 0x8000)));
        }
        return this.blocks.get(bank)!;
    }

    // Frame `index` of frame table `frames` of a bank, as PSX parts (the first
    // on top). palShift is added to the parts' Saturn palette numbers;
    // squeeze [num, den]: narrower still, x num / den of the 4/5
    // (gdn_assets.py SCENE_SQUEEZE).
    frame(stage: SaturnStage, bank: number, frames: number, index: number, palShift: number = 0,
          squeeze: [number, number] = [1, 1]): PsxPart[] {
        const st = this.state;
        const pals = stage.palettes(bank);
        const sat = stage.frame(frames, index);
        // narrowed from their edges, not centre and width, so that parts that
        // touch on the Saturn share a PSX column edge too
        const spans: [number, number, number, number][] = [];
        for (const [, cx, cy, img] of sat) {
            const [sw, sh] = stage.image(bank, img);
            const top = cy - Math.floor(sh / 2);
            spans.push([roundHalfEven(((cx - sw / 2) * 4 * squeeze[0]) / (5 * squeeze[1])),
                        roundHalfEven(((cx + sw / 2) * 4 * squeeze[0]) / (5 * squeeze[1])), top, top + sh]);
        }
        const parts: PsxPart[] = [];
        // JOIN_BANKS: per part, where its kept pixels came from
        const joins: [PsxPart, Map<string, number>, number, boolean][] = [];
        sat.forEach(([attr, cx, cy, img], i) => {
            // (4: a narrower look's own copy of the image, see squeeze)
            const flip = (attr & 0x10 ? 2 : 0) | (attr & 0x20 ? 1 : 0) |
                (squeeze[0] !== 1 || squeeze[1] !== 1 ? 4 : 0);
            const [left, right, top, bottom] = spans[i];
            const nw = Math.max(1, right - left);
            const kf = k3(bank, img, flip);
            st.nwMax.set(kf, Math.max(nw, st.nwMax.get(kf) ?? 0));
            if (st.bleedBanks.has(bank)) {
                // the edges another part of the frame meets
                let bleed = 0;
                spans.forEach(([l2, r2, t2, b2], j) => {
                    if (j !== i && t2 < bottom && top < b2) {
                        if (Math.abs(r2 - left) <= 1 && l2 < left) {
                            bleed |= 1;
                        }
                        if (Math.abs(l2 - right) <= 1 && r2 > right) {
                            bleed |= 2;
                        }
                    }
                    if (j !== i && l2 < right && left < r2) {
                        if (Math.abs(b2 - top) <= 1 && t2 < top) {
                            bleed |= 4;
                        }
                        if (Math.abs(t2 - bottom) <= 1 && b2 > bottom) {
                            bleed |= 8;
                        }
                    }
                });
                st.bleed.set(kf, (st.bleed.get(kf) ?? 0) | bleed);
            }
            const [q, u, v, w, h] = this.place(stage, bank, img, flip, nw);
            const [tpage, quad] = this.quadrants[q];
            // a trimmed image: its content's place in the image
            const nwKey = Math.max(nw, st.nwMax.get(kf) ?? nw);
            const [tdx, tdy] = st.trim.get(k4([bank, img, flip, nwKey])) ?? [0, 0];
            const sh = stage.image(bank, img)[1];
            const hb = st.bleedBanks.has(bank) ? 1 : 0;
            const vb = st.bleedRows && st.bleedBanks.has(bank) ? 1 : 0;
            const pal = pyMod((attr >> 8) + palShift, pals.length);
            const block = this.blocks.get(bank);
            parts.push({
                flags: 0,
                x: left - hb + tdx + (st.partDx.get(k2(bank, img)) ?? 0) * (flip & 2 ? -1 : 1) +
                    (st.frameDx.get(k3(bank, index, img)) ?? 0),
                y: (tdx !== 0 || tdy !== 0 || st.trimBanks.has(bank) ? cy - Math.floor(sh / 2) + tdy
                    : cy - Math.floor(h / 2)) - vb,
                width: w + 2 * hb,
                height: h + 2 * vb,
                clut: block !== undefined ? block + pal : this.clut(pals[pal]),
                tileset: (tpage << 2) | quad,
                left: u - hb,
                top: v - vb,
                right: u + w + hb,
                bottom: v + h + vb,
            });
            if (st.joinBanks.has(bank)) {
                if (hb || tdx !== 0 || tdy !== 0) {
                    throw new Error("JOIN_BANKS: no BLEED / TRIM banks");
                }
                const sw = stage.image(bank, img)[0];
                const [rows, cols] = PsxSpriteSheet.narrowed(stage, bank, img, nwKey, st);
                const sx0 = cx - Math.floor(sw / 2);
                const sy0 = cy - Math.floor(sh / 2);
                const pos = new Map<string, number>(); // Saturn pixel -> its PSX column in the part
                for (let yy = 0; yy < sh; yy++) {
                    for (let j = 0; j < rows[0].length; j++) {
                        if (rows[yy][j] && j < cols[yy].length) {
                            const c = cols[yy][j];
                            const X = sx0 + (flip & 2 ? sw - 1 - c : c);
                            const Y = sy0 + (flip & 1 ? sh - 1 - yy : yy);
                            pos.set(X + "," + Y, flip & 2 ? rows[0].length - 1 - j : j);
                        }
                    }
                }
                let area = 0;
                for (const r of rows) {
                    for (const px of r) {
                        if (px) {
                            area++;
                        }
                    }
                }
                joins.push([parts[parts.length - 1], pos, area, st.frameDx.has(k3(bank, index, img))]);
            }
        });
        if (joins.length) {
            PsxSpriteSheet.join(joins);
        }
        // the Saturn draws the last part on top, the PSX the first
        return parts.reverse();
    }

    // saturn_sprites._join (JOIN_BANKS): moves each part (largest first) by up
    // to 2 px so the pixels touching another part across a Saturn join keep
    // their offset
    static join(joins: [PsxPart, Map<string, number>, number, boolean][]): void {
        const order = joins.map((_, i) => i).sort((a, b) => joins[b][2] - joins[a][2]);
        const done: number[] = [];
        for (const i of order) {
            const [part, pos, , pinned] = joins[i];
            // an overlay (an eye on a face): most of it on top of placed parts
            let over = 0;
            if (done.length) {
                for (const key of pos.keys()) {
                    if (done.some((k) => joins[k][1].has(key))) {
                        over++;
                    }
                }
            }
            if (done.length && !pinned && over * 2 < pos.size) {
                const score = new Map<number, number>();
                for (const [key, xo] of pos) {
                    const [X, Y] = key.split(",").map(Number);
                    for (const k of done) {
                        const bpos = joins[k][1];
                        const bx0 = joins[k][0].x;
                        for (const dX of [-1, 0, 1]) {
                            for (const dY of [-1, 0, 1]) {
                                const b = bpos.get((X + dX) + "," + (Y + dY));
                                if (b === undefined || (dX === 0 && dY === 0) || bpos.has(key)) {
                                    continue;
                                }
                                const need = bx0 + b - (part.x + xo) - dX;
                                if (need >= -2 && need <= 2) {
                                    score.set(need, (score.get(need) ?? 0) + 1);
                                }
                            }
                        }
                    }
                }
                if (score.size) {
                    // max by (count, -|need|), the first of equals (Python's max)
                    let best: number | null = null;
                    for (const [k, n] of score) {
                        if (best === null || n > score.get(best)! ||
                            (n === score.get(best)! && -Math.abs(k) > -Math.abs(best))) {
                            best = k;
                        }
                    }
                    if (best && score.get(best)! > (score.get(0) ?? 0) && score.get(best)! >= 3) {
                        part.x += best;
                    }
                }
            }
            done.push(i);
        }
    }

    // A part for one image whose top-left corner sits at (dx, dy), with the
    // given 16 colours (STP set); flip as frame()'s (stored flipped).
    imagePart(stage: SaturnStage, bank: number, img: number, dx: number, dy: number, colours: number[],
              flip: number = 0): PsxPart {
        const [q, u, v, w, h] = this.place(stage, bank, img, flip);
        const sw = stage.image(bank, img)[0];
        const [tpage, quad] = this.quadrants[q];
        return {
            flags: 0,
            x: roundHalfEven(((dx + sw / 2) * 4) / 5 - w / 2),
            y: dy,
            width: w,
            height: h,
            clut: this.clut(colours, true),
            tileset: (tpage << 2) | quad,
            left: u,
            top: v,
            right: u + w,
            bottom: v + h,
        };
    }

    // 4bpp, 128x128, as LoadTPage takes it (low nibble first)
    quadrantPixels(q: number): Uint8Array {
        const page = this.pages[q];
        const out = new Uint8Array(128 * 64);
        for (let i = 0; i < out.length; i++) {
            out[i] = page[2 * i] | (page[2 * i + 1] << 4);
        }
        return out;
    }

    usedQuadrants(): number {
        let m = -1;
        for (const p of this.placed.values()) {
            m = Math.max(m, p[0]);
        }
        return m + 1;
    }
}
