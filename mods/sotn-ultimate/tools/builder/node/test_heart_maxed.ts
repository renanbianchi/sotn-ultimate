// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_heart_maxed.ts [DISC.bin]
// src/heart_maxed.ts against gen_heart_maxed.py: the caption made from
// disks/us/DRA.BIN (the file splat extracted the Python's sheet from) -> the
// same bytes as the build's build/us/mod/resident/heart_maxed.h. With
// DISC.bin (a built image): made from that image's DRA.BIN, and checked
// against the bytes compiled into its BIN/ULTIMATE.BIN as well.
import * as fs from "node:fs";
import * as path from "node:path";
import { IsoFs } from "../src/disc.ts";
import { md5 } from "../src/md5.ts";
import { buildHeartMaxed } from "../src/heart_maxed.ts";
import { parseCArrays, symbolAddresses } from "./c_arrays.ts";
import { fileSource, ROOT } from "./util.ts";

const HDR = path.join(ROOT, "build/us/mod/resident/heart_maxed.h");
const MAP = path.join(ROOT, "build/us/mod/resident/resident.map");
const BASE = 0x80099000; // BIN/ULTIMATE.BIN's load address
const NAME = "g_ModHeartMaxed";
const disc = process.argv[2];
const iso = disc ? await IsoFs.open(fileSource(disc)) : null;
const dra = iso ? await iso.readFile("DRA.BIN") : new Uint8Array(fs.readFileSync(path.join(ROOT, "disks/us/DRA.BIN")));
const ts = new Uint8Array(buildHeartMaxed(dra));
const ref = parseCArrays(HDR).find((a) => a.name === NAME);
const py = ref ? new Uint8Array(ref.values) : new Uint8Array(0);
let ok = ts.length === 288 && py.length === ts.length && ts.every((v, i) => v === py[i]);
console.log("%s: %d bytes, ts %s, python %s%s", NAME, ts.length, md5(ts), md5(py), ok ? " IDENTICAL" : " DIFFER");
if (iso) {
    const ult = await iso.readFile("BIN/ULTIMATE.BIN");
    const at = (symbolAddresses(MAP, ROOT).get(NAME) ?? []).map((a) => a - BASE);
    const hit = at.some((o) => o >= 0 && ts.every((v, i) => ult[o + i] === v));
    console.log("%s in the image's BIN/ULTIMATE.BIN (offset %s): %s", NAME,
                at.map((o) => "0x" + o.toString(16)).join(",") || "-", hit ? "IDENTICAL" : "DIFFER");
    ok &&= hit;
}
console.log("heart_maxed (%s): %s", disc ? "disc image" : "build files", ok ? "IDENTICAL" : "DIFFER");
process.exit(ok ? 0 : 1);
