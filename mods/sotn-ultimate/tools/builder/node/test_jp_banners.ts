// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_jp_banners.ts
//   src/jp_banners.ts against the build's pictures (jp_banners.py ->
//   build/us/mod/jpb/JPB.BIN), from disks/us and disks/saturn
import * as fs from "node:fs";
import * as path from "node:path";
import { buildJpBanners } from "../src/jp_banners.ts";
import { ROOT } from "./util.ts";

const t0 = Date.now();
const pics = await buildJpBanners({
    us: async (p) => new Uint8Array(fs.readFileSync(path.join(ROOT, "disks/us", p))),
    saturn: async (p) => new Uint8Array(fs.readFileSync(path.join(ROOT, "disks/saturn", p))),
});
const jpb = fs.readFileSync(path.join(ROOT, "build/us/mod/jpb/JPB.BIN"));
let bad = 0;
const offs = new Set<number>();
for (const [k, pic] of pics) {
    const at = jpb.indexOf(Buffer.from(pic));
    if (at < 0) {
        console.log("DIFFERS %s (%d bytes)", k, pic.length);
        bad++;
    } else {
        offs.add(at % (4 * 0x800));
    }
}
console.log("%d / %d pictures found in JPB.BIN, picture offsets in a slot: %s (%d ms)", pics.size - bad, pics.size,
            [...offs].map((o) => "0x" + o.toString(16)).join(" "), Date.now() - t0);
process.exit(bad ? 1 : 0);
