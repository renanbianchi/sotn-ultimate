// SPDX-License-Identifier: AGPL-3.0-or-later
// The "Heart maxed" caption (src/progression/vessel.c) from the disc's own
// caption sheet: mods/sotn-ultimate/tools/gen_heart_maxed.py, ported step
// for step (node/test_heart_maxed.ts checks it). The sheet is DRA's
// text_item_up (128x128 4bpp, cmpgfx at DRA.BIN 0x2217C), which the dev
// build reads as splat's assets/dra/us/text_item_up.png. Output: the array
// g_ModHeartMaxed of build/us/mod/resident/heart_maxed.h (24 rows of 12
// bytes), compiled into BIN/ULTIMATE.BIN.
import { sotnInflate } from "./stage_sprites.ts";

export const DRA_TEXT_ITEM_UP = 0x2217C; // DRA.BIN file offset (US)

const ROW = 0x18; // "Heart max up": rows 0x18..0x2F
const X0 = 72; // the columns replaced
const X1 = 96;

type Px = Map<string, [number, number, number]>; // "dx,dy" -> [dx, dy, index]

// dra: the US DRA.BIN -> g_ModHeartMaxed's 288 bytes, row after row
export function buildHeartMaxed(dra: Uint8Array): number[] {
    const packed = sotnInflate(dra.subarray(DRA_TEXT_ITEM_UP));
    if (packed.length < 128 * 64) {
        throw new Error("heart_maxed: text_item_up inflates to " + packed.length + " bytes");
    }
    // the sheet's pixel (x, y): the PNG's pixels, low nibble first
    const S = (x: number, y: number): number => (packed[y * 64 + (x >> 1)] >> ((x & 1) * 4)) & 15;
    const row: number[][] = [];
    for (let y = 0; y < 24; y++) {
        row.push(Array.from({ length: 128 }, (_, x) => S(x, ROW + y)));
    }
    const take = (x0: number, x1: number, y0: number, y1: number): Px => {
        const out: Px = new Map();
        for (let y = y0; y <= y1; y++) {
            for (let x = x0; x <= x1; x++) {
                if (S(x, y)) {
                    out.set((x - x0) + "," + (y - y0), [x - x0, y - y0, S(x, y)]);
                }
            }
        }
        return out;
    };
    const put = (px: Px, x: number, y: number): void => {
        for (const [dx, dy, v] of px.values()) {
            if (0 <= y + dy - ROW && y + dy - ROW < 24 && 0 <= x + dx && x + dx < 128) {
                const r = row[y + dy - ROW];
                r[x + dx] = Math.max(r[x + dx], v);
            }
        }
    };
    // "up" cleared (the "x" of "max" ends at x 73)
    for (const r of row) {
        for (let x = 74; x < 128; x++) {
            r[x] = 0;
        }
    }
    // the e of "Life" on the Heart row's baseline, right after the x
    put(take(28, 34, 9, 15), 73, 33);
    // the d: the p of "up" (bowl and tail) turned 180 degrees
    const p = [...take(80, 93, 33, 44).values()].filter(([dx, dy]) => (dy <= 6 && dx >= 5) || (dy >= 7 && dx <= 8));
    const w = 13;
    const h = 11;
    const d: Px = new Map();
    for (const [dx, dy, v] of p) {
        d.set((w - dx) + "," + (h - dy), [w - dx, h - dy, v]);
    }
    put(d, 73 + 7 - 3, 33 - (h - 6));
    // no lone pixels (a leftover of the p's box)
    for (let y = 0; y < 24; y++) {
        for (let x = X0; x < X1; x++) {
            if (!row[y][x]) {
                continue;
            }
            let near = false;
            for (const j of [-1, 0, 1]) {
                for (const i of [-1, 0, 1]) {
                    if ((i || j) && 0 <= y + j && y + j < 24 && 0 <= x + i && x + i < 128 && row[y + j][x + i]) {
                        near = true;
                    }
                }
            }
            if (!near) {
                row[y][x] = 0;
            }
        }
    }
    const out: number[] = [];
    for (const r of row) {
        for (let x = X0; x < X1; x += 2) {
            out.push(r[x] | (r[x + 1] << 4));
        }
    }
    return out;
}
