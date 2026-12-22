// SPDX-License-Identifier: AGPL-3.0-or-later
// The music loop caches' audio (mods/sotn-ultimate/tools/gen_saturn_music.py
// write_cache / write_cache_xa, ported; mods/sotn-ultimate/docs/sound_banks.md):
// for each cached track, the loop start's first sectors as a 16-bit stereo WAV,
// boosted to the XA's level, which the bank converters put in their banks
// (src/stage_sounds.ts addCache). Cut from the Saturn's audio (44100 Hz,
// satxa wav) or, for gen_saturn_music.py CACHE_FROM_XA, from the track's own
// XA as the builder encodes it (37800 Hz, satxa dec). Where the cache starts
// and how long it is come from gen_saturn_music.py's build (its
// build/us/mod_xa_cache.json, in the manifest): cache_skip needs the track's
// timers, which are compiled into DRA with the loop configs.
import { makeWav, roundHalfEven, type AudioModule } from "./audio.ts";
import type { IsoFs } from "./disc.ts";
import { encodeSaturnTrack, type MusicTrack } from "./saturn_music.ts";

type Files = Pick<IsoFs, "readFile">;

// one cached track (gen_saturn_music.py CACHE)
export interface XaCacheTrack {
    pcm: string; // the Saturn SD/ file
    key: string; // the bank's key (gdn, prs, rgdn, rprs, ricent, cen)
    trackId: number; // its first config id (MOD_XA_CACHE_<KEY>): the bank's header carries it
    skip: number; // cache_skip: input samples into the loop where the cache starts
    sectors: number; // cache_sectors: XA sectors of loop it covers
    fromXa: boolean; // CACHE_FROM_XA: cut from the track's decoded XA
    introSectors: number; // satxa enc's intro_sectors (the loop entry's sector)
    wait: number; // cache_wait, its loop config's spare byte (in DRA already: node/test_xa_cache.ts checks it)
}

export interface XaCacheConfig {
    tracks: XaCacheTrack[];
    tail: number; // CACHE_TAIL: 44100 Hz samples past the pick-up
    boost: number; // CACHE_BOOST
}

const XA_RATE = 37800;
const SATURN_RATE = 44100;

// a 16-bit stereo WAV's rate and samples (interleaved)
function wavData(w: Uint8Array): { rate: number; pcm: Int16Array } {
    const v = new DataView(w.buffer, w.byteOffset, w.byteLength);
    let rate = 0;
    let o = 12;
    while (o + 8 <= w.length) {
        const id = String.fromCharCode(w[o], w[o + 1], w[o + 2], w[o + 3]);
        const n = v.getUint32(o + 4, true);
        if (id === "fmt ") {
            if (v.getUint16(o + 10, true) !== 2 || v.getUint16(o + 22, true) !== 16) {
                throw new Error("cache: not a 16-bit stereo WAV");
            }
            rate = v.getUint32(o + 12, true);
        } else if (id === "data") {
            const len = Math.min(n, w.length - o - 8) >> 1;
            const pcm = new Int16Array(len);
            for (let i = 0; i < len; i++) {
                pcm[i] = v.getInt16(o + 8 + 2 * i, true);
            }
            return { rate, pcm };
        }
        o += 8 + n + (n & 1);
    }
    throw new Error("cache: WAV without data");
}

// frames [from, from + count) of a stereo WAV's samples, scaled by gain
// (gen_saturn_music.py: Python's round, half to even), as a WAV at rate
function cut(pcm: Int16Array, from: number, count: number, gain: number, rate: number, what: string): Uint8Array {
    const v = pcm.subarray(2 * from, Math.min(pcm.length, 2 * (from + count)));
    let peak = 0;
    for (const x of v) {
        peak = Math.max(peak, Math.abs(x));
    }
    if (!(peak * gain < 32767)) {
        throw new Error(what + ": the boosted cache clips");
    }
    return makeWav(Int16Array.from(v, (x) => Math.max(-32768, Math.min(32767, roundHalfEven(x * gain)))), rate, 2);
}

function run(a: AudioModule, args: string[], what: string): void {
    const rc = a.callMain(args);
    if (rc) {
        throw new Error("satxa " + args[0] + " (" + what + ") failed (" + rc + ")");
    }
}

// gen_saturn_music.py write_cache: the Saturn loop's first sectors (x 2352
// input samples each: satxa enc puts the loop start on a sector boundary)
export async function cacheFromSaturn(a: AudioModule, saturn: Files, c: XaCacheConfig, t: XaCacheTrack,
                                      track: MusicTrack): Promise<Uint8Array> {
    const src = await saturn.readFile("SD/" + t.pcm);
    let loop = new DataView(src.buffer, src.byteOffset, src.byteLength).getUint32(12, false);
    if (track.jump?.length) { // (the loop start after the jump's crossfade)
        loop = track.jump[1] + Math.floor(track.jump[2] / 2);
    }
    a.FS.writeFile("/cache.pcm", src);
    run(a, ["wav", "/cache.pcm", "/cache.wav"], t.pcm);
    const w = wavData(a.FS.readFile("/cache.wav"));
    a.FS.unlink("/cache.pcm");
    a.FS.unlink("/cache.wav");
    if (w.rate !== SATURN_RATE) {
        throw new Error(t.pcm + ": not 44100 Hz");
    }
    return cut(w.pcm, loop + t.skip, t.sectors * 2352 - t.skip + c.tail, track.gain * c.boost, SATURN_RATE, t.pcm);
}

// gen_saturn_music.py write_cache_xa: the same from the track's XA (its
// encode, xa), decoded: 37800 Hz, the track's gain already in it
export function cacheFromXa(a: AudioModule, xa: Uint8Array, c: XaCacheConfig, t: XaCacheTrack): Uint8Array {
    const k = XA_RATE / SATURN_RATE;
    a.FS.writeFile("/cache.xa", xa);
    // (encodeSaturnTrack's sectors: file 100, channel 0)
    run(a, ["dec", "/cache.xa", "/cache.wav", "100", "0"], t.pcm);
    const w = wavData(a.FS.readFile("/cache.wav"));
    a.FS.unlink("/cache.xa");
    a.FS.unlink("/cache.wav");
    if (w.rate !== XA_RATE) {
        throw new Error(t.pcm + ": the XA decode is not 37800 Hz");
    }
    const skip = roundHalfEven(t.skip * k);
    // (the loop start: the entry sector, satxa enc's loop on a boundary)
    return cut(w.pcm, t.introSectors * 2016 + skip, t.sectors * 2016 - skip + roundHalfEven(c.tail * k), c.boost,
               XA_RATE, t.pcm);
}

export interface CacheInputs {
    saturn: Files;
    audio: () => Promise<AudioModule>;
    music: { tracks: MusicTrack[]; minSeconds: number; cache: XaCacheConfig };
}

// every cached track's WAV, by key; the CACHE_FROM_XA tracks' encodes too
// (by Saturn file: the music converter takes them as they are)
export interface CacheAudio {
    wavs: Map<string, Uint8Array>;
    ids: Map<string, number>;
    encoded: Map<string, Uint8Array>;
}

// made once per Saturn disc: the stage, Entrance, CEN and character bank
// converters all take theirs from here
const made = new WeakMap<object, Promise<CacheAudio>>();

export function cacheAudio(inp: CacheInputs): Promise<CacheAudio> {
    let p = made.get(inp.saturn);
    if (!p) {
        p = makeCacheAudio(inp);
        made.set(inp.saturn, p);
    }
    return p;
}

async function makeCacheAudio(inp: CacheInputs): Promise<CacheAudio> {
    const out: CacheAudio = { wavs: new Map(), ids: new Map(), encoded: new Map() };
    const c = inp.music.cache;
    for (const t of c.tracks) {
        const track = inp.music.tracks.find((x) => x.pcm === t.pcm);
        if (!track) {
            throw new Error("cache " + t.key + ": " + t.pcm + " is not a music track");
        }
        // a fresh module each (satxa enc keeps its buffers)
        const a = await inp.audio();
        if (t.fromXa) {
            const xa = await encodeSaturnTrack(inp.saturn, a, track, inp.music.minSeconds);
            out.encoded.set(t.pcm, xa);
            out.wavs.set(t.key, cacheFromXa(await inp.audio(), xa, c, t));
        } else {
            out.wavs.set(t.key, await cacheFromSaturn(a, inp.saturn, c, t, track));
        }
        out.ids.set(t.key, t.trackId);
    }
    return out;
}

// a cache's WAV and track id
export async function cacheOf(inp: CacheInputs, key: string): Promise<{ wav: Uint8Array; trackId: number }> {
    const r = await cacheAudio(inp);
    const wav = r.wavs.get(key);
    if (!wav) {
        throw new Error("no loop cache " + key + " (gen_saturn_music.py CACHE)");
    }
    return { wav, trackId: r.ids.get(key)! };
}
