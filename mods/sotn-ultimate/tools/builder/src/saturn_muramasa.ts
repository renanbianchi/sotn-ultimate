// SPDX-License-Identifier: AGPL-3.0-or-later
// The Saturn Muramasa's sword wave (weapon 56, Saturn balance: src/weapon/w_056.c):
// a byte-exact port of mods/sotn-ultimate/tools/port_saturn_muramasa.py (its
// docstring has the story). The Saturn's crescent (WEAPON0 slot 56, images
// 6-9 of its first bank, palette 8), each image narrowed to PS1 proportions
// and cut into bands of 8 rows packed into the empty strip of the art page
// (rows 88-127, columns 1-127); frames 81-91 of w_056_1 draw them; the
// palette goes to w056_sat_colours.
//
// Inputs: the Saturn disc (WEAPON0.PRG/.CHR), and the PS1 disc's WEAPON0.BIN /
// WEAPON1.BIN for the strip's column 0 (the PS1's, which the strip leaves).
// Outputs:
// - ranges: BIN/WEAPON0.BIN and BIN/WEAPON1.BIN's slot 56 art page, rows
//   88-127 (64 bytes each: f_056.png / f1_056.png through png2bin);
// - arrays: the frames w_056_1_81..91 (as src/weapon/gen/w_056_1.h has them,
//   from assets/weapon/w_056_1.animset.json) and w056_sat_colours
//   (mods/sotn-ultimate/src/items/weapon/mod/w_056_saturn.h), compiled into
//   both files' slot 56 code.
import { roundHalfEven } from "./dsp.ts";
import { psxColour, SaturnWeapon, WEAPON_SLOT, type DiscRead, type NumArray, type Range } from "./saturn_weapons.ts";

export const MURAMASA = 56;
const FRAMES = [81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91];
const IMAGES = [6, 7, 8, 9];
const SAT_PAL = 8;
export const MURAMASA_CLUT = 23;
const STRIP_X = 1;
const STRIP_Y = 88;
const STRIP_W = 127;
const STRIP_H = 40;
const BAND = 8;
const PAGE_ROW = 128; // bytes of an art page row (256 pixels, 4 bits each)

type Rows = number[][];

function check(ok: boolean, what: string): void {
    if (!ok) {
        throw new Error("saturn muramasa: " + what);
    }
}

// port_saturn_muramasa.narrow: 4 of every 5 columns, each the brightest of
// the columns it covers
function narrow(rows: Rows): Rows {
    const w = rows[0].length;
    const nw = Math.floor((w * 4) / 5);
    const spans: [number, number][] = [];
    for (let x = 0; x < nw; x++) {
        const a = Math.floor((x * w) / nw);
        spans.push([a, Math.max(a + 1, Math.ceil(((x + 1) * w) / nw))]);
    }
    return rows.map((r) => spans.map(([a, b]) => Math.max(...r.slice(a, b))));
}

export interface MuramasaPort {
    strip: Rows; // STRIP_H rows of STRIP_W pixels
    frames: Map<number, NumArray>; // frame -> its s16 array (w_056_1_<frame>)
    colours: number[];
}

export function convertMuramasa(prg: Uint8Array, chr: Uint8Array): MuramasaPort {
    const sw = new SaturnWeapon(prg, chr, MURAMASA);
    const [bank, table] = sw.bankList[0];
    // the bands: image -> [y in the image, x0, rows trimmed to x0..]
    const bands = new Map<number, [number, number, Rows][]>();
    for (const img of IMAGES) {
        const rows = narrow(sw.image(bank, img)[2]);
        const list: [number, number, Rows][] = [];
        for (let y = 0; y < rows.length; y += BAND) {
            const band = rows.slice(y, y + BAND);
            const xs: number[] = [];
            for (let x = 0; x < rows[0].length; x++) {
                if (band.some((r) => r[x])) {
                    xs.push(x);
                }
            }
            if (xs.length) {
                list.push([y, xs[0], band.map((r) => r.slice(xs[0], xs[xs.length - 1] + 1))]);
            }
        }
        bands.set(img, list);
    }
    // shelf packing, widest first (a stable sort, as Python's)
    const strip: Rows = Array.from({ length: STRIP_H }, () => new Array(STRIP_W).fill(0));
    const shelves = new Array(STRIP_H / BAND).fill(0);
    const placed = new Map<string, [number, number]>();
    const all: [number, number, number, Rows][] = [];
    for (const img of IMAGES) {
        for (const [y, x0, rows] of bands.get(img)!) {
            all.push([img, y, x0, rows]);
        }
    }
    all.sort((p, q) => q[3][0].length - p[3][0].length);
    for (const [img, y, , rows] of all) {
        const w = rows[0].length;
        const s = shelves.findIndex((used) => used + w <= STRIP_W);
        check(s >= 0, "the crescent doesn't fit the free strip");
        rows.forEach((r, yy) => {
            for (let x = 0; x < w; x++) {
                strip[s * BAND + yy][shelves[s] + x] = r[x];
            }
        });
        placed.set(img + "," + y, [STRIP_X + shelves[s], STRIP_Y + s * BAND]);
        shelves[s] += w;
    }
    // the frames (positions narrowed from the parts' edges)
    const frames = new Map<number, NumArray>();
    for (const i of FRAMES) {
        const parts: number[][] = [];
        for (const [attr, cx, cy, img] of sw.frame(table, i)) {
            check((attr & 0x10) === 0 && attr >> 8 === SAT_PAL, "frame " + i + " attr 0x" + attr.toString(16));
            const [iw, ih] = sw.image(bank, img);
            const left = roundHalfEven(((cx - iw / 2) * 4) / 5);
            const top = cy - Math.floor(ih / 2);
            const flip = attr & 0x20 ? 1 : 0;
            for (const [y, x0, rows] of bands.get(img)!) {
                const [u, v] = placed.get(img + "," + y)!;
                const w = rows[0].length;
                const h = rows.length;
                parts.push([flip, left + x0, top + (flip ? ih - y - h : y), w, h, MURAMASA_CLUT, 0,
                            u, v, u + w, v + h]);
            }
        }
        // (the PS1 draws a frame's first part on top) as the animset's
        // compiled frame: the part count, the parts, zeros to the size
        // sotn-assets gives it
        const n = parts.length;
        const vals = [n, ...parts.reverse().flat()];
        const size = n * 11 + 1 + (n & 1 ? 2 : 1);
        while (vals.length < size) {
            vals.push(0);
        }
        frames.set(i, { size: 2, values: vals });
    }
    const colours = sw.palettes(bank)[SAT_PAL].map((c, j) => (j === 0 ? 0 : psxColour(c, false)));
    return { strip, frames, colours };
}

export interface MuramasaResult {
    ranges: Map<string, Range[]>; // disc path -> ranges
    arrays: Map<string, NumArray>; // "BIN/WEAPON<h>.BIN#56@<name>" -> numbers
}

// Everything, from the Saturn disc and the PS1 one
export async function buildMuramasa(saturn: DiscRead, ps1: DiscRead): Promise<MuramasaResult> {
    const r = convertMuramasa(await saturn("WEAPON0.PRG"), await saturn("WEAPON0.CHR"));
    const ranges = new Map<string, Range[]>();
    const arrays = new Map<string, NumArray>();
    for (const hand of [0, 1]) {
        const file = "BIN/WEAPON" + hand + ".BIN";
        const retail = await ps1(file);
        const page = MURAMASA * WEAPON_SLOT;
        const rows: Range[] = [];
        for (let y = 0; y < STRIP_H; y++) {
            const at = page + (STRIP_Y + y) * PAGE_ROW;
            // pixels 0-127 of the row (two a byte, the left one in the low
            // nibble): the PS1's column 0, then the strip
            const px = [retail[at] & 15, ...r.strip[y]];
            const b = new Uint8Array(PAGE_ROW / 2);
            for (let i = 0; i < b.length; i++) {
                b[i] = px[2 * i] | (px[2 * i + 1] << 4);
            }
            rows.push({ offset: at, bytes: b });
        }
        ranges.set(file, rows);
        for (const [i, a] of r.frames) {
            arrays.set(file + "#" + MURAMASA + "@w_056_1_" + i, a);
        }
        arrays.set(file + "#" + MURAMASA + "@w056_sat_colours", { size: 2, values: r.colours });
    }
    return { ranges, arrays };
}
