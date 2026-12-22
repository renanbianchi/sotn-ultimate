// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/test_xa_cache.ts [SATURN_TRACK1.bin]
// src/xa_cache.ts (the release builder's loop-cache audio) against the
// build's: each cached track's WAV, made from the Saturn disc (its image when
// given, else disks/saturn) with the manifest's cache settings
// (gen_saturn_music.py's build/us/mod_xa_cache.json), must be identical to
// gen_saturn_music.py's build/us/mod_xa_cache_<key>.wav. Also checks those
// settings against the build's loop configs (build/us/mod_xa_music.json,
// src/dra/mod_xa_music.h): each track's config id and its loop config's
// spare byte (the hand-back's frame, cache_wait).
import * as fs from "node:fs";
import * as path from "node:path";
import { IsoFs } from "../src/disc.ts";
import { md5 } from "../src/md5.ts";
import { cacheAudio } from "../src/xa_cache.ts";
import { audioModule } from "./audio_cli.ts";
import { musicConfig } from "./make_hollow.ts";
import { fileSource, ROOT, xaCacheId } from "./util.ts";

const saturn = process.argv[2] ? await IsoFs.open(fileSource(process.argv[2]))
    : { readFile: async (p: string): Promise<Uint8Array> => new Uint8Array(fs.readFileSync(path.join(ROOT, "disks/saturn", p))) };
const music = musicConfig();
const configs: number[][] = JSON.parse(fs.readFileSync(path.join(ROOT, "build/us/mod_xa_music.json"), "utf8"));
const RETAIL_CONFIGS = 563; // gen_saturn_music.py (assets/dra/us/xa_music_config.yaml)
let bad = 0;
for (const t of music.cache.tracks) {
    const id = xaCacheId(t.key);
    const loop = configs[t.trackId - RETAIL_CONFIGS + 1];
    const ok = id === t.trackId && loop?.[5] === t.wait;
    bad += ok ? 0 : 1;
    console.log("%s (%s): config %d (header %d), spare byte %d (config %s): %s", t.key, t.pcm, t.trackId, id, t.wait,
                loop?.[5], ok ? "same" : "DIFFERS");
}
const t0 = performance.now();
const r = await cacheAudio({ saturn, audio: audioModule, music });
console.log("cache audio made in %s s", ((performance.now() - t0) / 1000).toFixed(1));
for (const t of music.cache.tracks) {
    const mine = r.wavs.get(t.key)!;
    const want = new Uint8Array(fs.readFileSync(path.join(ROOT, "build/us/mod_xa_cache_" + t.key + ".wav")));
    const ok = md5(mine) === md5(want);
    bad += ok ? 0 : 1;
    console.log("%s: %s, %d bytes: %s", t.key, t.fromXa ? "from the XA" : "from the Saturn audio", mine.length,
                ok ? "IDENTICAL" : "DIFFERS (build " + want.length + " bytes)");
}
console.log(bad ? "FAIL: " + bad + " differ" : "OK: every loop cache as the build's");
process.exit(bad ? 1 : 0);
