// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_saturn_muramasa.ts [DISC.bin]
// src/saturn_muramasa.ts (the port of port_saturn_muramasa.py) against what
// the build left: the art pages build/us/assets/weapon/f_056.bin and
// build/us/assets/weapon1/f1_056.bin (png2bin of the PNGs the script wrote),
// the frames in src/weapon/gen/w_056_1.h, the colours in
// mods/sotn-ultimate/src/items/weapon/mod/w_056_saturn.h, and every range and
// array where it is in build/us/WEAPON0.BIN / WEAPON1.BIN (slot 56: the art
// page, the code through its link map), or in DISC's files when given. Also
// that slot 56's art page differs from retail only in the strip.
// Inputs straight from disks/saturn and disks/us.
import * as fs from "node:fs";
import * as path from "node:path";
import { IsoFs } from "../src/disc.ts";
import { buildMuramasa, MURAMASA } from "../src/saturn_muramasa.ts";
import { WEAPON_SLOT } from "../src/saturn_weapons.ts";
import { arrayBytes, parseCArrays, symbolAddresses } from "./c_arrays.ts";
import { fileSource, ROOT } from "./util.ts";

const rd = (d: string) => async (p: string): Promise<Uint8Array> => new Uint8Array(fs.readFileSync(path.join(ROOT, d, p)));
let bad = 0;

function report(what: string, ok: boolean, detail = ""): void {
    console.log((ok ? "ok   " : "FAIL ") + what + (detail ? " " + detail : ""));
    if (!ok) {
        bad++;
    }
}

const same = (a: Uint8Array, b: Uint8Array): boolean => a.length === b.length && a.every((v, i) => v === b[i]);

const r = await buildMuramasa(rd("disks/saturn"), rd("disks/us"));
const disc = process.argv[2] ? await IsoFs.open(fileSource(process.argv[2])) : null;
const built = async (file: string): Promise<Uint8Array> =>
    disc ? disc.readFile(file) : rd("build/us")(path.basename(file));
// the slot's code: its link map, the address of the file's first byte
const MAPS: Record<string, [string, number]> = {
    "BIN/WEAPON0.BIN": ["build/us/weapon/w0_056.map", 0x8017A000 - (MURAMASA * WEAPON_SLOT + 0x4000)],
    "BIN/WEAPON1.BIN": ["build/us/mod/weapon1/w1_056.map", 0x8017D000 - (MURAMASA * WEAPON_SLOT + 0x4000)],
};
const PAGES: Record<string, string> = {
    "BIN/WEAPON0.BIN": "build/us/assets/weapon/f_056.bin",
    "BIN/WEAPON1.BIN": "build/us/assets/weapon1/f1_056.bin",
};

for (const [file, ranges] of r.ranges) {
    const data = await built(file);
    const page = new Uint8Array(fs.readFileSync(path.join(ROOT, PAGES[file])));
    const slot = MURAMASA * WEAPON_SLOT;
    let diskDiff = 0;
    let pageDiff = 0;
    const inStrip = new Set<number>();
    for (const g of ranges) {
        diskDiff += g.bytes.some((v, i) => v !== data[g.offset + i]) ? 1 : 0;
        pageDiff += g.bytes.some((v, i) => v !== page[g.offset - slot + i]) ? 1 : 0;
        for (let i = 0; i < g.bytes.length; i++) {
            inStrip.add(g.offset + i);
        }
    }
    report(file + " strip rows (" + ranges.length + " x " + ranges[0].bytes.length + " bytes at 0x" +
           ranges[0].offset.toString(16) + ") == " + (disc ? process.argv[2] : "build/us"), diskDiff === 0,
           diskDiff ? diskDiff + " rows differ" : "");
    report(file + " strip rows == " + PAGES[file], pageDiff === 0, pageDiff ? pageDiff + " rows differ" : "");
    const retail = await rd("disks/us")(file);
    let other = 0;
    for (let i = slot; i < slot + 0x4000; i++) {
        if (data[i] !== retail[i] && !inStrip.has(i)) {
            other++;
        }
    }
    report(file + " slot " + MURAMASA + " art differs from retail only in the strip", other === 0,
           other ? other + " other bytes" : "");
}

const gen = new Map(parseCArrays(path.join(ROOT, "src/weapon/gen/w_056_1.h")).map((a) => [a.name, a]));
const hdr = new Map(parseCArrays(path.join(ROOT, "mods/sotn-ultimate/src/items/weapon/mod/w_056_saturn.h"))
    .map((a) => [a.name, a]));
const syms = new Map<string, Map<string, number[]>>();
for (const [key, a] of r.arrays) {
    const [fileSlot, name] = key.split("@");
    const file = fileSlot.split("#")[0];
    const want = gen.get(name) ?? hdr.get(name);
    const ok = !!want && want.size === a.size && JSON.stringify(want.values) === JSON.stringify(a.values);
    const [map, base] = MAPS[file];
    if (!syms.has(map)) {
        syms.set(map, symbolAddresses(path.join(ROOT, map), ROOT));
    }
    const at = syms.get(map)!.get(name);
    const bytes = arrayBytes({ name, size: a.size, values: a.values });
    const data = await built(file);
    const onDisc = !!at && at.length === 1 && same(data.subarray(at[0] - base, at[0] - base + bytes.length), bytes);
    report(key + " (" + bytes.length + " bytes) == " + (gen.has(name) ? "gen/w_056_1.h" : "w_056_saturn.h") +
           ", and in " + (disc ? "the disc" : "build/us") + " at its symbol", ok && onDisc,
           !ok ? "values differ" : !onDisc ? "not found at " + JSON.stringify(at) : "");
}

console.log(bad ? bad + " FAILED" : "all ok: IDENTICAL");
process.exit(bad ? 1 : 0);
