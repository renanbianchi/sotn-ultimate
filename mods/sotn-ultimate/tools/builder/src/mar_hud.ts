// SPDX-License-Identifier: AGPL-3.0-or-later
// Maria's Saturn HUD art in F_GAME2's empty VRAM -> build/us/F_GAME2.BIN
// (the disc's BIN/F_GAME2.BIN): a byte-exact port of mods/sotn-ultimate/tools/gen_mar_hud.py
// (see its header for the layout). Reads the Saturn's MARIA.PRG and MAR_W.CHR
// and the PS1's BIN/F_GAME2.BIN; returns the whole new file.
export type DiscRead = (path: string) => Promise<Uint8Array>;

const PRG_BASE = 0x060a5000;
const RES_TABLE = 0x060c6d68;
const CHR_ORDER = [1, 2, 3, 8, 4, 6, 5, 7, 9, 10, 11, 12];
const CHUNK_X = [0x200, 0x220, 0x200, 0x220, 0x240, 0x260, 0x240, 0x260, 0x280,
    0x2a0, 0x280, 0x2a0, 0x2c0, 0x2e0, 0x2c0, 0x2e0, 0x300, 0x320,
    0x300, 0x320, 0x340, 0x360, 0x340, 0x360, 0x380, 0x3a0, 0x380,
    0x3a0, 0x3c0, 0x3e0, 0x3c0, 0x3e0];
const TPAGE_X = 0x200;
const TPAGE_Y = 0x100;
const PLATE_DROP = new Set([12, 13, 14, 15, 16, 44, 48, 58, 59, 60, 61, 62, 63, 77, 78, 79]);

type Rows = number[][];

const be16 = (d: Uint8Array, o: number): number => (d[o] << 8) | d[o + 1];
const be32 = (d: Uint8Array, o: number): number => ((d[o] << 24) | (d[o + 1] << 16) | (d[o + 2] << 8) | d[o + 3]) >>> 0;

function check(ok: boolean, what: string): void {
    if (!ok) {
        throw new Error("mar hud: " + what);
    }
}

function packageImages(prg: Uint8Array, chr: Uint8Array, res: number): [number, number, Rows][] {
    let base = 0;
    for (const r of CHR_ORDER) {
        let o = be32(prg, RES_TABLE - PRG_BASE + r * 12) - PRG_BASE;
        const recs: [number, number, number][] = [];
        let size: number;
        for (;;) {
            const w = prg[o];
            const h = prg[o + 1];
            const u = be16(prg, o + 2);
            o += 4;
            if (w === 0 && h === 0) {
                size = u * 8;
                break;
            }
            recs.push([w * 2, h * 2, u * 8]);
        }
        if (r === res) {
            return recs.map(([w, h, off]) => {
                const d = chr.subarray(base + off, base + off + (w * h) / 2);
                const px: number[] = [];
                for (const b of d) {
                    px.push(b >> 4, b & 15);
                }
                const rows: Rows = [];
                for (let y = 0; y < h; y++) {
                    rows.push(px.slice(y * w, (y + 1) * w));
                }
                return [w, h, rows] as [number, number, Rows];
            });
        }
        base += size;
    }
    throw new Error("mar hud: resource " + res);
}

const cols = (rows: Rows, keep: number[]): Rows => rows.map((row) => keep.map((c) => row[c]));
const range = (n: number): number[] => Array.from({ length: n }, (_, i) => i);

// (u, v, rows) blocks in tpage 0x18
export function marHudArt(prg: Uint8Array, chr: Uint8Array): [number, number, Rows][] {
    const img = packageImages(prg, chr, 5);
    const art: [number, number, Rows][] = [];
    const [hw, , holder] = img[5];
    const held = cols(holder, range(hw).filter((c) => (2 + c) % 5 !== 4));
    // the HP fill's light line (its column 1, x 7) on up the empty tube:
    // holder column 5, rows 2-91, palette 0x108's colour 1 (gen_mar_hud.py;
    // user 2026-12-19)
    for (let y = 2; y < 92; y++) {
        if (held[y][5] !== 0 || held[y].includes(1)) {
            throw new Error("mar hud: holder row " + y + " not as expected");
        }
        held[y][5] = 1;
    }
    art.push([128, 136, held]);
    const [pw, , plate] = img[0];
    art.push([168, 136, cols(plate, range(pw).filter((c) => !PLATE_DROP.has(c)))]);
    for (let n = 0; n < 10; n++) {
        art.push([168 + 7 * n, 160, cols(img[6 + n][2], range(7))]);
    }
    const tile = img[17][2];
    const row = [3, 4, 6, 7].map((c) => tile[0][c]).concat([0], [3, 4, 6].map((c) => tile[0][c]));
    const bars: Rows = [];
    for (let i = 0; i < 96; i++) {
        bars.push(row);
    }
    art.push([240, 136, bars]);
    for (const [u, v, rows] of art) {
        check(u + rows[0].length <= 256 && v + rows.length <= 232, "block " + u + "," + v);
        for (const r of rows) {
            check(r.every((c) => c !== undefined), "short image");
        }
    }
    check(art[0][2][0].length === 38 && art[1][2][0].length === 64, "widths");
    return art;
}

function chunkOffset(hx: number, vy: number): number {
    for (let i = 0; i < CHUNK_X.length; i++) {
        const x = CHUNK_X[i];
        const y = ((i << 6) & 0x80) + 0x100;
        if (x <= hx && hx < x + 32 && y <= vy && vy < y + 128 && i !== 0x1a) {
            return i * 0x2000 + (vy - y) * 64 + (hx - x) * 2;
        }
    }
    throw new Error("mar hud: no chunk for " + hx + "," + vy);
}

// the SOTN graphics compression (tools/sotn-assets/sotn/inflate.go): 4bpp
// nibbles, the first one the low half of its byte
export function sotnInflate(src: Uint8Array): Uint8Array {
    let srcPos = 8;
    const dict = src.subarray(0, 8);
    let readFlag = 0;
    let writeFlag = 0;
    const dst: number[] = [];
    const readNibble = (): number => {
        if (readFlag === 0) {
            readFlag = 1;
            return (src[srcPos] >> 4) & 15;
        }
        readFlag = 0;
        srcPos++;
        return src[srcPos - 1] & 15;
    };
    const writeNibble = (ch: number): void => {
        if (writeFlag === 0) {
            writeFlag = 1;
            dst.push(ch);
        } else {
            writeFlag = 0;
            dst[dst.length - 1] = (dst[dst.length - 1] + (ch << 4)) & 0xff;
        }
    };
    for (;;) {
        const op = readNibble();
        if (op === 0) {
            let amount = readNibble() << 4;
            amount += readNibble() + 0x13;
            for (; amount > 0; amount--) {
                writeNibble(0);
            }
        } else if (op === 1) {
            writeNibble(readNibble());
        } else if (op === 2) {
            const ch = readNibble();
            writeNibble(ch);
            writeNibble(ch);
        } else if (op === 3) {
            writeNibble(readNibble());
            writeNibble(readNibble());
        } else if (op === 4) {
            writeNibble(readNibble());
            writeNibble(readNibble());
            writeNibble(readNibble());
        } else if (op === 5) {
            const ch = readNibble();
            for (let amount = readNibble() + 3; amount > 0; amount--) {
                writeNibble(ch);
            }
        } else if (op === 6) {
            for (let amount = readNibble() + 3; amount > 0; amount--) {
                writeNibble(0);
            }
        } else if (op === 15) {
            return Uint8Array.from(dst);
        } else {
            const kind = dict[op - 7] & 0xf0;
            const amount = dict[op - 7] & 0x0f;
            if (kind === 0x10) {
                writeNibble(amount);
            } else if (kind === 0x20) {
                writeNibble(amount);
                writeNibble(amount);
            } else if (kind === 0x60) {
                for (let count = amount + 3; count > 0; count--) {
                    writeNibble(0);
                }
            }
        }
    }
}

// gen_mar_hud.ric_wide_box (Ultimate's three-digit hearts, user 2026-12-01):
// Richter's holder box with 8 more interior columns (u12-19 again after u19),
// from his own pixels, at tpage 0x1B u0-15 v104-117 (empty)
const RIC_TPAGE_X = 0x2c0;
const RIC_BOX_U = 0;
const RIC_BOX_V = 104;

function ricWideBox(data: Uint8Array): void {
    const half = (o: number): number => data[o] | (data[o + 1] << 8);
    const ricPx = (u: number, v: number): number =>
        (half(chunkOffset(RIC_TPAGE_X + (u >> 2), TPAGE_Y + v)) >> (4 * (u % 4))) & 15;
    const wide = (u: number, v: number): number => ricPx(u < 20 ? u : u - 8, v);
    for (let y = 0; y < 14; y++) {
        for (let x = 0; x < 16; x++) {
            const u = RIC_BOX_U + x;
            const v = RIC_BOX_V + y;
            const off = chunkOffset(RIC_TPAGE_X + (u >> 2), TPAGE_Y + v);
            let val = half(off);
            check(((val >> (4 * (u % 4))) & 15) === 0, "Richter's box spot not empty");
            val |= wide(23 + x, 1 + y) << (4 * (u % 4));
            data[off] = val & 0xff;
            data[off + 1] = val >> 8;
        }
    }
}

// gen_mar_hud.mar2_wide_top: the PSP Maria's holder top (her HUD sheet, PSP
// maria.bin hud_en: cmpgfx at 0x2E500, 128x128 4bpp), rows 0-31, 8 px wider
// (columns 17 and 23 / 18 and 22 four more times each), in F_GAME2's empty
// block at VRAM x 1008-1017 y 448-479
const MAR2_HUD_OFFSET = 0x2e500;
const MAR2_TOP_X = 1008;
const MAR2_TOP_Y = 448;

function mar2WideTop(data: Uint8Array, mariaBin: Uint8Array): void {
    const sheet = sotnInflate(mariaBin.subarray(MAR2_HUD_OFFSET));
    const src = (x: number, y: number): number => {
        const b = sheet[(y * 128 + x) >> 1];
        return x & 1 ? b >> 4 : b & 15;
    };
    const rep = (a: number, b: number): number[] => [
        ...Array.from({ length: a + 1 }, (_, i) => i), a, a, a, a,
        ...Array.from({ length: b - a }, (_, i) => a + 1 + i), b, b, b, b,
        ...Array.from({ length: 31 - b }, (_, i) => b + 1 + i)];
    for (let v = 0; v < 32; v++) {
        const cols = v < 16 ? rep(17, 23) : rep(18, 22);
        check(cols.length === 40, "her top's columns");
        for (let hx = 0; hx < 10; hx++) {
            const off = chunkOffset(MAR2_TOP_X + hx, MAR2_TOP_Y + v);
            check(data[off] === 0 && data[off + 1] === 0, "her top's spot not empty");
            let val = 0;
            for (let k = 0; k < 4; k++) {
                val |= (src(cols[hx * 4 + k], v) & 15) << (4 * k);
            }
            data[off] = val & 0xff;
            data[off + 1] = val >> 8;
        }
    }
}


// --- the minimap's character frames in F_GAME2 (gen_minimap_frames.py, run
// after gen_mar_hud.py: Richter's Bronze, the Saturn Maria's Vine (pieces of
// her HUD holder, a recipe: no pixels), the PSP Maria's Silver (drawn, with
// curls from her PSP HUD sheet); Alucard's Gold goes into F_GAME, PS1 art)
const VINE_ORI: [number, number, number, number][] = [[1, 0, 0, 1], [-1, 0, 0, 1], [1, 0, 0, -1], [-1, 0, 0, -1], [0, 1, 1, 0], [0, -1, 1, 0], [0, 1, -1, 0], [0, -1, -1, 0]];
const VINE_PIECES: [number, [number, number]][] = [[0, [-19, 32]], [0, [14, 32]], [1, [55, 12]], [2, [7, 31]], [0, [10, -17]], [2, [-11, 34]], [4, [-4, 1]], [5, [43, -13]], [5, [45, 13]], [1, [53, -29]], [7, [43, 70]], [5, [43, 24]], [4, [9, -12]], [0, [10, -2]], [6, [-21, 103]], [0, [-32, 7]], [4, [15, -1]], [5, [42, 27]], [5, [61, 22]], [0, [-10, -25]]];
const VINE_SYMS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
const VINE_MAP: string[] = ["...................................................",
    "....DDBDDBDDDDDDBDDDMAD.MMC..Q...CCC..F............",
    "..BBDDDDDDDDDBDDDDDDAFDCCCCCCCACCCCACCCCCCCAAAAAA..",
    ".BBBDDDDDDDDDDDDDDDDDADCCCCCCACCCCCCCCCCCCCACAAAA..",
    ".BBBQN.N...............................M.MPAAAAAA..",
    ".BBBNNN.................................MGGAAA.AAA.",
    "BBBBQ.....................................CAGA.AAAA",
    "BBBB.......................................AAA..AA.",
    "BBBB.......................................AAA.....",
    "B.BB......................................AAAAA....",
    "BBBB.....................................AAAAAA....",
    "BBBB.....................................AAAAAA....",
    "BBBB......................................AAAA.....",
    ".BBB.......................................AA......",
    "..BB.......................................AA......",
    "BBBB.......................................AAA.....",
    "BBBB.......................................AAA.A...",
    "BBBB.......................................AAAAAA..",
    "BBBB.......................................ALAAAA..",
    "BBIB.......................................AFAAAA..",
    "BRIB.......................................AAAAAA..",
    "B.IB.......................................AAA.AA..",
    "B.GB.......................................AFA..AA.",
    "BBGB.......................................AFAA.AA.",
    "BBIB.......................................APAA.AA.",
    "BBIB.......................................AAA.AA..",
    "BLBB.......................................AAK.AA..",
    "B.BB.......................................AAA.AA..",
    "BBLBD.....................................KAKA.AA..",
    "BBBBIIK.................................LHKAGA.AA..",
    "BBBBEL.I...............................H.CRAKA..A..",
    "BBBBEEEEEEBEBEEEEEEEEAEFJJOHHFAFFFHAAIHCGJHAIA.....",
    "BBEBEEEEEEEEEEEEEEEEEEEFFJFFJFCACGRGGHOSJJPACA.....",
    "BB.B....K..S...OOLGGT.FGJHH.FGCOGAHH..FFCFC........",
    "B..B..............................................."];
const SILVER_PIECES: [number, [number, number]][] = [[1, [30, -2]], [1, [60, -2]], [6, [7, 56]], [2, [62, 7]], [0, [24, 12]], [1, [51, 1]], [7, [125, 101]], [7, [9, 42]]];
const SILVER_MAP: string[] = ["........................CCC............DFE........",
    ".....................................CCCHCDCC.....",
    "...CDDC.............................DHCCCCDCFC....",
    "..AG...D............................FF...CCC.D....",
    "..GD.DD....................................BFD....",
    "..AAA.......................................FB....",
    ".EHA.......................................8.G....",
    ".EAA..............................................",
    ".EEA..............................................",
    "..EA..............................................",
    "..EG..............................................",
    "...E..............................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "..................................................",
    "...AA.........................................BB..",
    "..AA...........................................BB.",
    "..AA...........................................BB.",
    ".AAA...........................................BBB",
    ".AAA...........................................BBB",
    "..AAA.........................................BBB.",
    "..AAA.........................................BBB.",
    "..AAAAAA...................................BBBBBB.",
    "...AAAAA...................................BBBBB..",
    "..................................................",
    ".................................................."];

function mmFrame(W: number, H: number, corner: string[], top: string, left: string): number[][] {
    const out = Array.from({ length: H }, () => new Array<number>(W).fill(0));
    const put = (x: number, y: number, c: string): void => {
        if (c !== ".") {
            out[y][x] = parseInt(c, 16);
        }
    };
    const ch = corner.length;
    const cw = corner[0].length;
    for (let x = cw; x < W - cw; x++) {
        [...top].forEach((c, i) => {
            put(x, i, c);
            put(x, H - 1 - i, c);
        });
    }
    for (let y = ch; y < H - ch; y++) {
        [...left].forEach((c, i) => {
            put(i, y, c);
            put(W - 1 - i, y, c);
        });
    }
    for (let y = 0; y < ch; y++) {
        for (let x = 0; x < cw; x++) {
            const c = corner[y][x];
            put(x, y, c);
            put(W - 1 - x, y, c);
            put(x, H - 1 - y, c);
            put(W - 1 - x, H - 1 - y, c);
        }
    }
    return out;
}

function mmDecal(out: number[][], pat: string[], cx: number, cy: number): void {
    const h = pat.length;
    const w = pat[0].length;
    pat.forEach((r, j) => [...r].forEach((c, i) => {
        if (c !== ".") {
            // (a negative index wraps, as the Python list: the top cross starts
            // a row above the frame, which lands on its bottom row)
            const r = cy - (h >> 1) + j;
            const col = cx - (w >> 1) + i;
            out[r < 0 ? r + out.length : r][col < 0 ? col + out[0].length : col] = parseInt(c, 16);
        }
    }));
}

function mmPx(data: Uint8Array, pageX: number, u: number, v: number): number {
    const off = chunkOffset(pageX + Math.floor(u / 4), 256 + v);
    return ((data[off] | (data[off + 1] << 8)) >> (4 * (((u % 4) + 4) % 4))) & 15;
}

function mmBronze(): number[][] {
    const W = 47;
    const H = 35;
    const out = mmFrame(W, H, [".....", ".....", "..666", "..6DC", "..6C2"], "..6C2", "..6C2");
    const br = mmFrame(W, H, ["66666", "6AAE6", "6A666", "6E6..", "666.."], ".....", ".....");
    for (let y = 0; y < H; y++) {
        for (let x = 0; x < W; x++) {
            if (br[y][x]) {
                out[y][x] = br[y][x];
            }
        }
    }
    return out;
}

function mmVine(data: Uint8Array): number[][] {
    return VINE_MAP.map((row, y) => [...row].map((sym, x) => {
        if (sym === ".") {
            return 0;
        }
        const [o, [dx, dy]] = VINE_PIECES[VINE_SYMS.indexOf(sym)];
        const [a, b, c, d] = VINE_ORI[o];
        return mmPx(data, 512, 128 + a * x + b * y + dx, 136 + c * x + d * y + dy);
    }));
}

function mmSilver(sheet: (x: number, y: number) => number): number[][] {
    const W = 47;
    const H = 35;
    const drawn = mmFrame(W, H, [".....", ".....", "..444", "..477", "..47F"], "..47F", "..47F");
    const cross = [".444.", ".474.", "44744", "47774", "44744", ".474.", ".474.", ".444."];
    mmDecal(drawn, cross, W >> 1, 3);
    mmDecal(drawn, cross, W >> 1, H - 4);
    const out = Array.from({ length: 36 }, () => new Array<number>(50).fill(0));
    drawn.forEach((row, y) => row.forEach((c, x) => {
        out[y + 1][x + 2] = c;
    }));
    SILVER_MAP.forEach((row, y) => [...row].forEach((sym, x) => {
        if (sym === ".") {
            return;
        }
        if (/[0-9]/.test(sym)) {
            out[y][x] = parseInt(sym, 10);
            return;
        }
        const [o, [dx, dy]] = SILVER_PIECES[VINE_SYMS.indexOf(sym)];
        const [a, b, c, d] = VINE_ORI[o];
        out[y][x] = sheet(a * x + b * y + dx, c * x + d * y + dy) & 15;
    }));
    return out;
}

function mmWrite(data: Uint8Array, img: number[][], vx: number, vy: number): void {
    const H = img.length;
    const W = img[0].length;
    const hw = (W + 3) >> 2;
    for (let y = 0; y < H; y++) {
        for (let hx = 0; hx < hw; hx++) {
            const off = chunkOffset(vx + hx, vy + y);
            check(data[off] === 0 && data[off + 1] === 0, "minimap frame spot not empty");
            let val = 0;
            for (let k = 0; k < 4; k++) {
                const x = hx * 4 + k;
                if (x < W) {
                    val |= img[y][x] << (4 * k);
                }
            }
            data[off] = val & 0xff;
            data[off + 1] = val >> 8;
        }
    }
}

// psp: the UMD (PSP_GAME/USRDIR/res/ps/...): the PSP Maria's HUD sheet
export async function buildMarHud(saturn: DiscRead, ps1: DiscRead, psp: DiscRead): Promise<Uint8Array> {
    const data = new Uint8Array(await ps1("BIN/F_GAME2.BIN"));
    check(data.length === 0x42000, "F_GAME2.BIN size");
    ricWideBox(data);
    const mariaBin = await psp("PSPBIN/maria.bin");
    mar2WideTop(data, mariaBin);
    for (let vy = 136; vy < 232; vy++) {
        for (let hx = 32; hx < 64; hx++) {
            const off = chunkOffset(TPAGE_X + hx, TPAGE_Y + vy);
            check(data[off] === 0 && data[off + 1] === 0, "target block not empty");
        }
    }
    const px = new Map<number, number>(); // u * 256 + v
    for (const [u, v, rows] of marHudArt(await saturn("MARIA.PRG"), await saturn("MAR_W.CHR"))) {
        rows.forEach((row, y) => row.forEach((c, x) => px.set((u + x) * 256 + v + y, c)));
    }
    for (let vy = 136; vy < 232; vy++) {
        for (let hx = 32; hx < 64; hx++) {
            let val = 0;
            for (let k = 0; k < 4; k++) {
                val |= (px.get((hx * 4 + k) * 256 + vy) ?? 0) << (4 * k);
            }
            const off = chunkOffset(TPAGE_X + hx, TPAGE_Y + vy);
            data[off] = val & 0xff;
            data[off + 1] = val >> 8;
        }
    }
    // the minimap's frames (gen_minimap_frames.py, after this file's art)
    const sheet = sotnInflate(mariaBin.subarray(MAR2_HUD_OFFSET));
    const sheetPx = (x: number, y: number): number => {
        const b = sheet[(y * 128 + x) >> 1];
        return x & 1 ? b >> 4 : b & 15;
    };
    mmWrite(data, mmBronze(), 532, 448);
    mmWrite(data, mmVine(data), 556, 424);
    mmWrite(data, mmSilver(sheetPx), 992, 448);
    return data;
}
