// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn -> PSX sprite narrowing by shape: tools/sprite_narrow.py, line for
// line (the same costs, the same ties: Python's min / max keep the first).
// See that file for the method. Used for saturn_sprites' SHAPE_BANKS.

type Rows = number[][];

const RARE = 1000; // deleting one of a colour's few pixels
const EDGE = 30; // opaque next to clear: the silhouette
const BEND = 2; // a seam's sideways step shears what it crosses
const BAND = 2; // how far a seam may stray from the even spread

class Cost {
    rare: Set<number>;
    lum: Map<number, number>;

    constructor(rows: Rows, lum: Map<number, number>) {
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
        const lim = Math.max(2, Math.floor(total / 200));
        this.rare = new Set([...cnt].filter(([, n]) => n <= lim).map(([v]) => v));
        this.lum = lum;
    }

    // the cost of p and q becoming neighbours (null: beyond the edge = clear)
    d(p: number | null, q: number | null): number {
        const a = p || 0;
        const b = q || 0;
        if (a === b) {
            return 0;
        }
        if (!a || !b) {
            return EDGE;
        }
        return 1 + Math.abs(this.lum.get(a)! - this.lum.get(b)!) / 4;
    }

    // deleting pixel v between L and R loses it unless a neighbour repeats it
    own(v0: number | null, L0: number | null, R0: number | null): number {
        const v = v0 || 0;
        const L = L0 || 0;
        const R = R0 || 0;
        if (v === L || v === R) {
            return 0;
        }
        if (this.rare.has(v)) {
            return RARE;
        }
        if (!v) {
            return 0;
        }
        return Math.min(this.d(v, L), this.d(v, R)) + (!L && !R ? EDGE : 0);
    }
}

function seams(rows: Rows, nw: number, lum: Map<number, number>): [Rows, number[][]] {
    const img = rows.map((r) => r.slice());
    const idx = rows.map((r) => r.map((_, i) => i));
    const h = img.length;
    const w = h ? img[0].length : 0;
    const drops = w - nw;
    if (drops <= 0 || nw <= 0) {
        return [img, idx];
    }
    const C = new Cost(rows, lum);
    const d = (p: number | null, q: number | null): number => C.d(p, q);
    for (let k = 0; k < drops; k++) {
        const cw = img[0].length;
        const centre = ((k + 0.5) * w) / drops - k;
        const lo = Math.max(0, Math.trunc(centre) - BAND);
        const hi = Math.min(cw - 1, Math.trunc(centre) + BAND);
        const INF = Infinity;
        const M: number[][] = [];
        const B: number[][] = [];
        for (let y = 0; y < h; y++) {
            M.push(new Array(cw).fill(INF));
            B.push(new Array(cw).fill(0));
        }
        for (let y = 0; y < h; y++) {
            const r = img[y];
            for (let x = lo; x <= hi; x++) {
                const L = x > 0 ? r[x - 1] : null;
                const R = x < cw - 1 ? r[x + 1] : null;
                const v = r[x] || 0;
                const cu = v === (L || 0) || v === (R || 0) ? 0 : d(L, R) + C.own(v, L, R);
                if (y === 0) {
                    M[y][x] = cu;
                    continue;
                }
                const up = img[y - 1][x];
                let best = INF;
                let bx = x;
                const tries: [number, number][] = [[x, 0], [x - 1, BEND * d(up, L) + 0.5],
                                                   [x + 1, BEND * d(up, R) + 0.5]];
                for (const [xp, extra] of tries) {
                    if (lo <= xp && xp <= hi && M[y - 1][xp] + extra < best) {
                        best = M[y - 1][xp] + extra;
                        bx = xp;
                    }
                }
                M[y][x] = best + cu;
                B[y][x] = bx;
            }
        }
        let x = lo;
        for (let c = lo + 1; c <= hi; c++) {
            if (M[h - 1][c] < M[h - 1][x]) {
                x = c;
            }
        }
        for (let y = h - 1; y >= 0; y--) {
            const nx = B[y][x];
            img[y].splice(x, 1);
            idx[y].splice(x, 1);
            x = nx;
        }
    }
    return [img, idx];
}

function colLoss(rows: Rows, C: Cost): number[] {
    const h = rows.length;
    const w = rows[0].length;
    const diff = (a: number, b: number): number => rows.reduce((n, r) => n + C.d(r[a], r[b]), 0);
    const big = h * RARE;
    const out: number[] = [];
    for (let c = 0; c < w; c++) {
        out.push(Math.min(c > 0 ? diff(c, c - 1) : big, c < w - 1 ? diff(c, c + 1) : big));
    }
    return out;
}

// twice the mirror axis, or null when the image isn't symmetric
export function symAxis(rows: Rows): number | null {
    const h = rows.length;
    const w = rows[0].length;
    const op: [number, number][] = [];
    for (let y = 0; y < h; y++) {
        for (let x = 0; x < w; x++) {
            if (rows[y][x]) {
                op.push([x, y]);
            }
        }
    }
    if (w <= 8 || !op.length) {
        return null;
    }
    let best: [number, number, number] | null = null;
    const q = Math.floor(w / 4);
    for (let a2 = w - 1 - q; a2 < w - 1 + q + 1; a2++) {
        let both = 0;
        let same = 0;
        for (const [x, y] of op) {
            const m = a2 - x;
            if (m >= 0 && m < w && rows[y][m]) {
                both++;
                if (rows[y][m] === rows[y][x]) {
                    same++;
                }
            }
        }
        const sc = (both + 2 * same) / op.length;
        if (best === null || sc > best[0]) {
            best = [sc, a2, both / op.length];
        }
    }
    return best![2] >= 0.85 ? best![1] : null;
}

// the columns kept, drops in mirrored pairs around a2 / 2 (null: no fit)
export function mirrorKeep(rows: Rows, nw: number, a2: number, lum: Map<number, number>): number[] | null {
    const h = rows.length;
    const w = rows[0].length;
    const drops = w - nw;
    const C = new Cost(rows, lum);
    const loss = colLoss(rows, C);
    const big = h * RARE;
    const units: [number, number, number, number[]][] = [];
    for (let x = 0; x < w; x++) {
        const m = a2 - x;
        if (m < x && m >= 0 && m < w) {
            continue;
        }
        const cols = m === x || !(m >= 0 && m < w) ? [x] : [x, m];
        units.push([x, cols.reduce((s, c) => s + loss[c], 0), cols.length, cols]);
    }
    const INF = Infinity;
    const n = units.length;
    const best: number[][] = [];
    const back: number[][] = [];
    for (let i = 0; i <= n; i++) {
        best.push(new Array(drops + 1).fill(INF));
        back.push(new Array(drops + 1).fill(0));
    }
    best[0][0] = 0;
    let acc = 0;
    units.forEach(([x, cost, cnt], i) => {
        acc += cnt;
        const share = (acc * drops) / w;
        for (let k = 0; k <= drops; k++) {
            const v = best[i][k];
            if (v === INF) {
                continue;
            }
            for (const take of [0, 1]) {
                const kk = k + take * cnt;
                if (kk > drops || Math.abs(kk - share) > 2) {
                    continue;
                }
                const adj = take && i && back[i][k] && units[i - 1][0] === x - 1;
                const nv = v + (take ? cost : 0) + (adj ? big : 0);
                if (nv < best[i + 1][kk]) {
                    best[i + 1][kk] = nv;
                    back[i + 1][kk] = take;
                }
            }
        }
    });
    if (best[n][drops] === INF) {
        return null;
    }
    const dropped = new Set<number>();
    let k = drops;
    for (let i = n; i > 0; i--) {
        if (back[i][k]) {
            for (const c of units[i - 1][3]) {
                dropped.add(c);
            }
            k -= units[i - 1][2];
        }
    }
    const keep: number[] = [];
    for (let c = 0; c < w; c++) {
        if (!dropped.has(c)) {
            keep.push(c);
        }
    }
    return keep;
}

// rows narrowed to nw columns -> [rows, per-row source columns]. lum: palette
// index -> brightness (r + g + b, 0..93)
export function narrow(rows: Rows, nw: number, lum: Map<number, number>): [Rows, number[][]] {
    if (!rows.length || nw >= rows[0].length) {
        return [rows.map((r) => r.slice()), rows.map((r) => r.map((_, i) => i))];
    }
    const a2 = symAxis(rows);
    if (a2 !== null) {
        const keep = mirrorKeep(rows, nw, a2, lum);
        if (keep !== null) {
            return [rows.map((r) => keep.map((c) => r[c])), rows.map(() => keep.slice())];
        }
    }
    return seams(rows, nw, lum);
}
