// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn port mod: the Librarian's bestiary pictures from the Saturn
// (TypeScript port of mods/sotn-ultimate/tools/build_monster2.py; record 19, the
// Ghost Skull's picture, when given NO1.BIN: ghost_portrait.py).
//
// The Saturn keeps its 164 pictures in OYAJI.CHR: a table at file offset
// 0x40000 of 164 {be32 offset from the table, be32 size}, each entry LZSS ->
// 0x2C00 bytes = 256-colour palette (BE RGB555) + 96x112 8bpp pixels, indexed
// by the Saturn list position (LIBRARY.PRG 0x1825C, 164 be16 enemy ids).
//
// The PS1 picture (BIN/MONSTER.BIN, a 0x5800-byte record per PS1 list
// position) is the same image as 96x112 LE 16-bit pixels with STP (0x8000)
// set, then 1024 bytes of retail "DRACULAX" filler. The conversion is lossless.
//
// MONSTER2.BIN: the 18 Saturn-only pictures in bestiary-bit order 146..
// (g_ModLibEnemy), then record 18: the PSP port's own Maria (hdbin/mo_139.bin,
// 96x112 LE 16-bit without STP / filler). MONSTER.BIN: the retail file with
// the 3 pictures the Saturn touched up replaced in place.
import { decompressLzss } from "./saturn_lzss.ts";

const REC = 0x5800;
const PIX = 96 * 112;
const RETAIL = 146;
const TOUCHED_UP = [0x043, 0x071, 0x182];
const TABLE = 0x40000;

export interface Monster2Inputs {
    oyaji: Uint8Array; // Saturn OYAJI.CHR
    library: Uint8Array; // Saturn LIBRARY.PRG
    monster: Uint8Array; // PS1 BIN/MONSTER.BIN
    pspMaria: Uint8Array; // PSP PSP_GAME/USRDIR/res/ps/hdbin/mo_139.bin
    bits: number[]; // g_ModLibEnemy: enemy id per bestiary bit (164)
    no1?: Uint8Array; // PS1 ST/NO1/NO1.BIN: the Ghost Skull's record (MOD_OUTER_WALL_GHOST)
}

// mods/sotn-ultimate/tools/ghost_portrait.py: the cut Outer Wall skull's
// picture drawn from its own sprite in the retail NO1.BIN (entity 0x51:
// animset 13, palette 0x228, graphics bank 3's block at VRAM 256,256, frame
// 1), 2x, centred on opaque black; 96x112 LE u16 with STP set
export function ghostPortrait(d: Uint8Array): Uint8Array {
    const BASE = 0x80180000;
    const [ANIMSET, UNK5A, PAL, BANK, FRAME, SCALE] = [13, 0x50, 0x228, 3, 1, 2];
    const W = 96;
    const H = 112;
    const dv = new DataView(d.buffer, d.byteOffset, d.byteLength);
    const rd32 = (a: number): number => dv.getUint32(a - BASE, true);
    const decompress = (src: number): number[] => {
        const dic = d.subarray(src - BASE, src - BASE + 8);
        let rp = (src - BASE + 8) * 2;
        const out: number[] = [];
        const rn = (): number => {
            const b = d[rp >> 1];
            const v = rp & 1 ? b & 15 : b >> 4;
            rp++;
            return v;
        };
        const zeros = (n: number): void => {
            for (let i = 0; i < n; i++) {
                out.push(0);
            }
        };
        for (;;) {
            const op = rn();
            if (op === 0) {
                const a = rn();
                const b = rn();
                zeros(a * 16 + b + 0x13);
            } else if (op === 1) {
                out.push(rn());
            } else if (op === 2) {
                const v = rn();
                out.push(v, v);
            } else if (op === 3) {
                const a = rn();
                out.push(a, rn());
            } else if (op === 4) {
                const a = rn();
                const b = rn();
                out.push(a, b, rn());
            } else if (op === 5) {
                const c = rn();
                const n = rn();
                for (let i = 0; i < n + 3; i++) {
                    out.push(c);
                }
            } else if (op === 6) {
                zeros(rn() + 3);
            } else if (op <= 14) {
                const ch = dic[op - 7];
                if ((ch & 0xf0) === 0x20) {
                    out.push(ch & 15, ch & 15);
                } else if ((ch & 0xf0) === 0x10) {
                    out.push(ch & 15);
                } else if ((ch & 0xf0) === 0x60) {
                    zeros((ch & 15) + 3);
                }
            } else {
                return out.slice(0, 0x4000);
            }
        }
    };
    const bank = rd32(rd32(BASE + 0x24) + 4 * BANK);
    check(rd32(bank) === 4, "ghost: bank kind");
    let e = bank + 4;
    while (rd32(e) !== 0x01000100) {
        check(rd32(e) !== 0xffffffff, "ghost: no block at 256,256");
        e += 12;
    }
    check(rd32(e + 4) === 0x00800080, "ghost: block size");
    const blk = decompress(rd32(e + 8));
    const pals = new Map<number, number[]>();
    const p = rd32(rd32(BASE + 0x18));
    check(rd32(p) === 5, "ghost: clut table");
    for (let q = p + 4; rd32(q) !== 0xffffffff; q += 12) {
        const dst = rd32(q);
        const cnt = rd32(q + 4);
        const src = rd32(q + 8);
        for (let k = 0; k < cnt >> 4; k++) {
            const pal: number[] = [];
            for (let i = 0; i < 16; i++) {
                pal.push(dv.getUint16(src - BASE + k * 32 + 2 * i, true));
            }
            pals.set((dst >> 4) + k, pal);
        }
    }
    const fp = rd32(rd32(rd32(BASE + 0x14) + 4 * ANIMSET) + 4 * FRAME);
    const cnt = dv.getUint16(fp - BASE, true);
    const spr = new Map<number, number>(); // insertion order as the Python dict
    const keyOf = (x: number, y: number): number => (x + 4096) * 8192 + (y + 4096);
    for (let k = 0; k < cnt; k++) {
        const h16 = (i: number): number => dv.getInt16(fp - BASE + 2 + 22 * k + 2 * i, true);
        const [fl, ox, oy, , , clut, ts, l, t, r, b] = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10].map(h16);
        check(ts + UNK5A === 0x50, "ghost: tpage");
        const pal = pals.get(PAL + clut)!;
        for (let yy = 0; yy < b - t; yy++) {
            for (let xx = 0; xx < r - l; xx++) {
                const v = blk[(t + yy) * 128 + l + xx];
                if (v) {
                    const sx = ox + (fl & 2 ? r - l - 1 - xx : xx);
                    const sy = oy + (fl & 1 ? b - t - 1 - yy : yy);
                    spr.set(keyOf(sx, sy), pal[v]);
                }
            }
        }
    }
    const pts = [...spr.keys()].map((k) => [Math.floor(k / 8192) - 4096, (k % 8192) - 4096]);
    const minX = Math.min(...pts.map((q) => q[0]));
    const minY = Math.min(...pts.map((q) => q[1]));
    const sw = (Math.max(...pts.map((q) => q[0])) - minX + 1) * SCALE;
    const sh = (Math.max(...pts.map((q) => q[1])) - minY + 1) * SCALE;
    check(sw <= W && sh <= H, "ghost: too big");
    const x0 = (W - sw) >> 1;
    const y0 = (H - sh) >> 1;
    const px = new Array<number>(W * H).fill(0x8000);
    for (const [k, c] of spr) {
        const x = Math.floor(k / 8192) - 4096;
        const y = (k % 8192) - 4096;
        for (let dy = 0; dy < SCALE; dy++) {
            for (let dx = 0; dx < SCALE; dx++) {
                px[(y0 + (y - minY) * SCALE + dy) * W + x0 + (x - minX) * SCALE + dx] = c | 0x8000;
            }
        }
    }
    const out = new Uint8Array(W * H * 2);
    px.forEach((v, i) => {
        out[2 * i] = v & 0xff;
        out[2 * i + 1] = v >> 8;
    });
    return out;
}

export interface Monster2Outputs {
    monster2: Uint8Array; // BIN/MONSTER2.BIN
    monster: Uint8Array; // BIN/MONSTER.BIN
}

function check(ok: boolean, what: string): void {
    if (!ok) {
        throw new Error("monster2: " + what);
    }
}

export function buildMonster2(inp: Monster2Inputs): Monster2Outputs {
    const { oyaji, library, monster, pspMaria, bits } = inp;
    check(monster.length === 147 * REC, "MONSTER.BIN size " + monster.length);
    check(bits.length === 164, "bestiary bits " + bits.length);
    const lib = new DataView(library.buffer, library.byteOffset, library.byteLength);
    const oy = new DataView(oyaji.buffer, oyaji.byteOffset, oyaji.byteLength);
    const satIds: number[] = [];
    for (let i = 0; i < 164; i++) {
        satIds.push(lib.getUint16(0x1825c + 2 * i, false));
    }
    const filler = monster.subarray(PIX * 2, REC);

    const record = (eid: number): Uint8Array => {
        const pos = satIds.indexOf(eid);
        check(pos >= 0, "enemy 0x" + eid.toString(16) + " not in the Saturn list");
        const o = oy.getUint32(TABLE + 8 * pos, false);
        const s = oy.getUint32(TABLE + 8 * pos + 4, false);
        const raw = decompressLzss(oyaji.subarray(TABLE + o, TABLE + o + s));
        check(raw.length === 0x2c00, "picture 0x" + eid.toString(16) + " size " + raw.length);
        const pal = new DataView(raw.buffer, raw.byteOffset, 0x200);
        const out = new Uint8Array(REC);
        const px = new DataView(out.buffer);
        for (let i = 0; i < PIX; i++) {
            const c = (pal.getUint16(2 * raw[0x200 + i], false) & 0x7fff) | 0x8000;
            px.setUint16(2 * i, c, true);
        }
        out.set(filler, PIX * 2);
        return out;
    };

    const monster2 = new Uint8Array((inp.no1 ? 20 : 19) * REC);
    for (let k = 0; k < 18; k++) {
        monster2.set(record(bits[RETAIL + k]), k * REC);
    }
    // the PSP's Maria: same size, set STP on every pixel (black = 0x8000)
    check(pspMaria.length === PIX * 2, "mo_139.bin size " + pspMaria.length);
    const maria = new DataView(monster2.buffer, 18 * REC, REC);
    const psp = new DataView(pspMaria.buffer, pspMaria.byteOffset, pspMaria.byteLength);
    for (let i = 0; i < PIX; i++) {
        maria.setUint16(2 * i, psp.getUint16(2 * i, true) | 0x8000, true);
    }
    monster2.set(filler, 18 * REC + PIX * 2);
    if (inp.no1) {
        monster2.set(ghostPortrait(inp.no1), 19 * REC);
        monster2.set(filler, 19 * REC + PIX * 2);
    }

    const mon = monster.slice();
    for (const eid of TOUCHED_UP) {
        const n = bits.indexOf(eid);
        check(n >= 0 && n < RETAIL, "touched-up enemy 0x" + eid.toString(16));
        const fresh = record(eid);
        let diff = 0;
        for (let i = 0; i < PIX; i++) {
            const a = n * REC + 2 * i;
            if (mon[a] !== fresh[2 * i] || mon[a + 1] !== fresh[2 * i + 1]) {
                diff++;
            }
        }
        check(diff > 0 && diff < 1000, "touch-up 0x" + eid.toString(16) + " changes " + diff + " pixels");
        mon.set(fresh, n * REC);
    }
    return { monster2, monster: mon };
}
