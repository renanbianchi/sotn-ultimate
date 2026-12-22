// SPDX-License-Identifier: AGPL-3.0-or-later
// node mods/sotn-ultimate/tools/builder/node/make_hollow.ts FULL.bin US_TRACK1.bin SATURN_TRACK1.bin PSP.iso OUTDIR
// The release side of the builder: blanks every Saturn/PSP span of the full
// image, writes the xdelta3 patch US Track 1 -> hollow image (-S none: the
// page's decoder reads no secondary compression) and manifest.json.
// - file spans: the file's sectors lose their user data + EDC/ECC (the
//   sector headers and subheaders stay)
// - XA spans: each stream is made here exactly as the builder will make it
//   (the same code, from the disc images), checked against the build's own
//   encode where there is one, located in SD/XA_STR1. (xa_map.ts), and
//   those sectors lose their audio
// Run it on the build that made FULL (build/us holds that build's dub.json).
import * as fs from "node:fs";
import * as path from "node:path";
import { execFileSync } from "node:child_process";
import { IsoFs } from "../src/disc.ts";
import { md5 } from "../src/md5.ts";
import { encodeSong, encodeVoice, makeWav, saturnClip, SATURN_VOICE_RATE } from "../src/audio.ts";
import { CONVERTERS, VOICES_PER_MODULE, type DubStream, type Manifest, type SongStream } from "../src/build.ts";
import { encodeSaturnTrack, type MusicTrack } from "../src/saturn_music.ts";
import { audioModule } from "./audio_cli.ts";
import { ROOT, bestiaryBits, fileSource, sfxConfig } from "./util.ts";
import { cenCfgIds } from "../src/cen_sounds.ts";
import { cenpCfgIds } from "../src/cenp_sounds.ts";
import { marCfgIds } from "../src/mar_sounds.ts";
import { STAGE_BANKS, stageCfgIds } from "../src/stage_sounds.ts";
import { XaIndex, toRuns } from "./xa_map.ts";
import { PspTextFinder } from "./psp_text_scan.ts";
import { locateArrays, type ArraySource } from "./array_spans.ts";
import { findPspCopies } from "./psp_copy_scan.ts";
import { findMonoRuns } from "./xa_mono_scan.ts";
import { MONO_PAYLOAD } from "../src/xa_mono.ts";
import { symbolAddresses } from "./c_arrays.ts";
import type { Ric2Syms } from "../src/ric2.ts";
import { satconvModule } from "./satconv.ts";
import { buildPrsLinks } from "../src/prs_links.ts";
import { DRA_GFX_EQUIP_ICON, DRA_PAL_EQUIP_ICON, ICON_BYTES, ICONS, PAL_BYTES, PALETTES } from "../src/saturn_icons.ts";
import { pspTextBytes, runSectors, type TextRun } from "../src/psp_text.ts";
import { buildJpBanners } from "../src/jp_banners.ts";
import { writeFile } from "../src/sector.ts";
import type { XaCacheConfig } from "../src/xa_cache.ts";

// The file and part converters run in this order, here and in the builder
// (src/build.ts buildDisc: the order their gens first come in the spans),
// each one's outputs on the disc before the next runs: a converter that
// reads the disc being built (psp_sfx, char_banks) must come after the ones
// that make what it reads
const FILE_SPANS: [string, string][] = [
    // NO3's bank first: psp_sfx builds the PSP dub's NO3 bank on top of it
    ["ST/NO3/SD_ZKNO3.VH", "no3_sounds"],
    ["ST/NO3/SD_ZKNO3.VB", "no3_sounds"],
    // NP3's too (its PSP / JP versions follow), with the Soul Prison's loop
    // cache (node/entrance_cache.ts)
    ["ST/NP3/SD_ZKNP3.VH", "np3_sounds"],
    ["ST/NP3/SD_ZKNP3.VB", "np3_sounds"],
    // the Saturn stages' banks too: their PSP / JP versions follow (psp_sfx)
    ...STAGE_BANKS.flatMap((b): [string, string][] => [[b.out + ".VH", "stage_sounds"], [b.out + ".VB", "stage_sounds"]]),
    ["BIN/MONSTER2.BIN", "monster2"],
    ["BIN/MONSTER.BIN", "monster2"],
    ["BIN/ALK_PSP.BIN", "psp_grunts"],
    ["BIN/RIH_PSP.BIN", "psp_grunts"],
    ["BIN/SFX_PSP.BIN", "psp_sfx"],
    ["BIN/MARIA_SD.BIN", "mar_sounds"],
    ["BIN/MARIA_SD_PSP.BIN", "mar_sounds"],
    ["BIN/MARIA2_SD.BIN", "mar2_sounds"],
    ["ST/CEN/SD_ZKCEN.VH", "cen_sounds"],
    ["ST/CEN/SD_ZKCEN.VB", "cen_sounds"],
    ["BIN/F_GAME2.BIN", "mar_hud"],
    ["F_MAP.BIN", "fmap"],
    ["ST/TE1/F_TE1.BIN", "stage_gdn"],
    ["ST/TE2/F_TE2.BIN", "stage_prs"],
    ["ST/TE3/F_TE3.BIN", "stage_rgdn"],
    ["ST/TE4/F_TE4.BIN", "stage_rprs"],
    ["ST/TE5/F_TE5.BIN", "stage_slb"],
    ["ST/NP3/F_NP3.BIN", "mod_rooms"],
    ["ST/NO3/F_NO3.BIN", "mod_rooms"],
    ["ST/RNO3/F_RNO3.BIN", "mod_rooms"],
    ["ST/WRP/F_WRP.BIN", "mod_rooms"],
    ["ST/RWRP/F_RWRP.BIN", "mod_rooms"],
];
// parts of files made here: [file, part, gen]; where each part is: partsOf()
// the self-describing converters (src/build.ts) and the link maps of the
// files their symbols are in: [map, address of the file's first byte]
const SELF_GENS = ["mar_assets", "mod_tables", "ric2", "saturn_weapons", "saturn_muramasa"];
const WEAPON_FILE = (w: number, hand: number): [string, [string, number]] =>
    ["BIN/WEAPON2.BIN#" + w + "." + hand, ["build/us/mod/weapons/w" + hand + "_0" + w + ".map",
     0x8017A000 + hand * 0x3000 - (((w - 60) * 2 + hand) * 0x7000 + 0x4000)]];
const SELF_MAPS: Record<string, [string, number]> = {
    "BIN/MARIA.BIN": ["build/us/mod/mar/mar.map", 0x8013C000],
    "DRA.BIN": ["build/us/dra.map", 0x800A0000],
    "ST/NP3/NP3.BIN": ["build/us/stnp3.map", 0x80180000],
    "ST/RNO3/RNO3.BIN": ["build/us/strno3.map", 0x80180000],
    "ST/NO3/NO3.BIN": ["build/us/stno3.map", 0x80180000],
    "ST/LIB/LIB.BIN": ["build/us/stlib.map", 0x80180000],
    ...Object.fromEntries([60, 61, 62, 63].flatMap((w) => [WEAPON_FILE(w, 0), WEAPON_FILE(w, 1)])),
    // the Muramasa's slot (56) in WEAPON0.BIN (hand 0) and WEAPON1.BIN (hand
    // 1, build_weapon1.sh's link): its art page, then its code
    "BIN/WEAPON0.BIN#56": ["build/us/weapon/w0_056.map", 0x8017A000 - (56 * 0x7000 + 0x4000)],
    "BIN/WEAPON1.BIN#56": ["build/us/mod/weapon1/w1_056.map", 0x8017D000 - (56 * 0x7000 + 0x4000)],
};
// generated C data compiled into disc files (node/array_spans.ts); a source
// is used once its gen has a converter in src/build.ts
const ARRAY_SOURCES: ArraySource[] = [
    { gen: "mod_rooms", disc: "ST/NP3/NP3.BIN", files: ["src/st/np3/mod_rooms.h"], map: "build/us/stnp3.map", base: 0x80180000 },
    { gen: "mod_rooms", disc: "ST/NO3/NO3.BIN", files: ["src/st/no3/mod_rooms.h"], map: "build/us/stno3.map", base: 0x80180000 },
    { gen: "mod_rooms", disc: "ST/RNO3/RNO3.BIN", files: ["src/st/rno3/mod_rooms.h"], map: "build/us/strno3.map", base: 0x80180000 },
    { gen: "mod_rooms", disc: "ST/WRP/WRP.BIN", files: ["src/st/wrp/mod_rooms.h"], map: "build/us/stwrp.map", base: 0x80180000 },
    { gen: "mod_rooms", disc: "ST/RWRP/RWRP.BIN", files: ["src/st/rwrp/mod_rooms.h"], map: "build/us/strwrp.map", base: 0x80180000 },
    { gen: "prs_links", disc: "ST/NO4/NO4.BIN", files: ["src/st/no4/mod_rooms.h"], map: "build/us/stno4.map", base: 0x80180000 },
    { gen: "prs_links", disc: "ST/RNO4/RNO4.BIN", files: ["src/st/rno4/mod_rooms.h"], map: "build/us/strno4.map", base: 0x80180000 },
    { gen: "prs_links", disc: "ST/NO0/NO0.BIN", files: ["src/st/no0/mod_rooms.h"], map: "build/us/stno0.map", base: 0x80180000 },
    { gen: "prs_links", disc: "ST/RNO0/RNO0.BIN", files: ["src/st/rno0/mod_rooms.h"], map: "build/us/strno0.map", base: 0x80180000 },
    { gen: "title_portraits", disc: "ST/SEL/SEL.BIN", files: ["src/st/sel/mod_charsel_gfx.h"], map: "build/us/stsel.map", base: 0x80180000 },
    { gen: "title_portraits", disc: "BIN/SELRIC2.BIN", files: ["src/st/sel/mod_charsel_gfx.h"], map: "build/us/stsel.map", base: 0x80180000 },
    { gen: "cen_maria", disc: "ST/CEN/CEN.BIN", files: ["mods/sotn-ultimate/src/characters/maria_saturn/mod_maria_boss_data.h"], map: "build/us/stcen.map", base: 0x80180000 },
    { gen: "stage_gdn", disc: "ST/TE1/TE1.BIN", files: ["mods/sotn-ultimate/src/garden/gdn"], map: "build/us/mod/gdn/stgdn.map", base: 0x80180000 },
    { gen: "stage_prs", disc: "ST/TE2/TE2.BIN", files: ["mods/sotn-ultimate/src/prison/prs"], map: "build/us/mod/prs/stprs.map", base: 0x80180000 },
    { gen: "stage_rgdn", disc: "ST/TE3/TE3.BIN", files: ["mods/sotn-ultimate/src/garden/rgdn"], map: "build/us/mod/rgdn/strgdn.map", base: 0x80180000 },
    { gen: "stage_rprs", disc: "ST/TE4/TE4.BIN", files: ["mods/sotn-ultimate/src/prison/rprs"], map: "build/us/mod/rprs/strprs.map", base: 0x80180000 },
    { gen: "stage_slb", disc: "ST/TE5/TE5.BIN", files: ["mods/sotn-ultimate/src/garden/slb"], map: "build/us/mod/slb/stslb.map", base: 0x80180000 },
    // the rumble patterns (mods/sotn-ultimate/tools/gen_sfx_rumble.py), in the resident module
    { gen: "sfx_rumble", disc: "BIN/ULTIMATE.BIN", files: ["build/us/mod/resident/rumble_sfx.h"], map: "build/us/mod/resident/resident.map", base: 0x80099000 },
    // the "Heart maxed" caption (mods/sotn-ultimate/tools/gen_heart_maxed.py), in the resident module
    { gen: "heart_maxed", disc: "BIN/ULTIMATE.BIN", files: ["build/us/mod/resident/heart_maxed.h"], map: "build/us/mod/resident/resident.map", base: 0x80099000 },
];
const PART_SPANS: [string, string, string][] = [
    ["BIN/JP_SD.BIN", "ALK", "psp_grunts"], ["BIN/JP_SD.BIN", "RIH", "psp_grunts"],
    ["BIN/JP_SD.BIN", "MAR2", "mar2_sounds"], ["BIN/JP_SD.BIN", "CENP", "cenp_sounds"],
    ["BIN/JP_SD.BIN", "SFX", "psp_sfx"],
    ["BIN/MARIA_SD_PS1.BIN", "PSP", "mar_sounds"], ["BIN/MARIA_SD_PS1.BIN", "MAR2", "mar2_sounds"],
    ["BIN/CENP.BIN", "PSP", "cenp_sounds"], ["BIN/CENP.BIN", "CEN_PS1", "cen_sounds"],
    ["BIN/CENP.BIN", "PSP_PS1", "cenp_sounds"],
    ["BIN/NO3RIDE.BIN", "PS1", "no3_sounds"], ["BIN/NO3RIDE.BIN", "PSP", "psp_sfx"],
    // (the last converter: it reads the ride's parts, NP3's bank and
    // SFX_PSP.BIN off the disc being built)
    ["BIN/NO3RIDE.BIN", "CHAR", "char_banks"],
];

// src/ric2.ts's link map addresses, as build_ric2.py (ric.map: a name's last
// definition) and build_bo6ric2.py & co. (their maps: the first) read them
function ric2SymsOf(): Ric2Syms {
    const read = (map: string, names: string[], last: boolean): Record<string, number> => {
        const out: Record<string, number> = {};
        for (const line of fs.readFileSync(path.join(ROOT, map), "utf8").split("\n")) {
            const m = /^\s+0x([0-9a-f]+)\s+(\w+)\s*$/.exec(line);
            if (m && names.includes(m[2]) && (last || !(m[2] in out))) {
                out[m[2]] = parseInt(m[1], 16);
            }
        }
        for (const n of names) {
            if (!(n in out)) {
                throw new Error(map + ": no " + n);
            }
        }
        return out;
    };
    return {
        ric: read("build/us/ric.map", ["richter_sprites", "spritebank0", "spritebank1", "g_RicStairSpr",
            "g_RicStairFrame", "g_RicStairUp", "g_RicStairLegs"], true),
        bo6: read("build/us/bobo6.map", ["richter_sprites", "D_us_801A39B0", "D_us_801A43A4", "D_us_8019E9A0"], false),
        top: read("build/us/sttop.map", ["richter_sprites", "g_ModTopRic2"], false),
        sel: read("build/us/stsel.map", ["D_8018D5D4"], false),
    } as unknown as Ric2Syms;
}

// file -> part -> [sector, sectors or null: to the end]
function partsOf(ride: number): Record<string, Record<string, [number, number | null]>> {
    return {
        // mods/sotn-ultimate/tools/gen_jp_sd.py PARTS
        "BIN/JP_SD.BIN": JSON.parse(python(
            "import gen_jp_sd as J; print(json.dumps({n: [J.offset(n), s] for n, _, s in J.PARTS}))")),
        // mods/sotn-ultimate/tools/build_disc.sh: her PSP bank, then the PSP Maria's (0x42
        // sectors each, src/dra/cd.c MOD_MAR_SD_SECTORS)
        "BIN/MARIA_SD_PS1.BIN": { PSP: [0, 0x42], MAR2: [0x42, null] },
        // mods/sotn-ultimate/tools/build_cenp.sh: CEN banks after the code (0x60000): the
        // PSP dub's and the Saturn boss's PS1-dub one (0x21800 bytes each, with
        // their loop caches), the PSP boss's (0x1C800)
        "BIN/CENP.BIN": { PSP: [0x60000 / 2048, 67], CEN_PS1: [0x81800 / 2048, 67], PSP_PS1: [0xA3000 / 2048, 57] },
        // mods/sotn-ultimate/tools/gen_no3_sounds.py: Richter's / Maria's NO3 bank, then the
        // PSP dub's (src/dra/cd.c MOD_NO3RIDE_SECTORS)
        // ... then the character sound banks' variants (src/char_banks.ts)
        "BIN/NO3RIDE.BIN": { PS1: [0, ride], PSP: [ride, ride], CHAR: [2 * ride, null] },
    };
}

// the character banks' numbers (src/build.ts Manifest charBanks): the PSP
// NP3 bank's place in SFX_PSP.BIN (gen_psp_sfx.py's src/dra/mod_psp_sfx.h),
// a BIN/NO3RIDE.BIN part's sectors
export function charBanksConfig(): { np3Psp: number; sectors: number } {
    const def = (p: string, name: string): number => {
        const m = new RegExp("#define " + name + " (\\w+)").exec(fs.readFileSync(path.join(ROOT, p), "latin1"));
        if (!m) {
            throw new Error(p + ": no " + name);
        }
        return Number(m[1]);
    };
    return { np3Psp: def("src/dra/mod_psp_sfx.h", "MOD_PSP_SFX_NP3"),
             sectors: def("mods/sotn-ultimate/src/disc/cd_mod_files.h", "MOD_NO3RIDE_SECTORS") };
}
const PSP_RES = "PSP_GAME/USRDIR/res/ps/";

// sfx_config.yaml (vab 1, the player banks): "prog,tone" -> the notes the game keys
function gruntNotes(): Record<string, number[]> {
    return JSON.parse(python(
        "import yaml; c = yaml.safe_load(open('assets/dra/us/sfx_config.yaml')); " +
        "n = {}; [n.setdefault('%d,%d' % (e['prog'], e['tone']), set()).add(e['note']) " +
        "for e in c if e['vabid'] == 1]; " +
        "print(json.dumps({k: sorted(v) for k, v in n.items()}))"));
}

function python(code: string): string {
    return execFileSync(path.join(ROOT, ".venv/bin/python"), ["-c",
        "import sys, json; sys.path.insert(0, 'mods/sotn-ultimate/tools'); " + code], { cwd: ROOT, encoding: "utf8" }).trim();
}

// gen_saturn_music.py TRACKS / MIN_SECONDS / ONESHOTS, read from the script;
// a track's own min_seconds and JUMP as satxa enc gets them there; the loop
// caches as its build wrote them (build/us/mod_xa_cache.json)
export function musicConfig(): { tracks: MusicTrack[]; minSeconds: number; songs: SongStream[];
                                 cache: XaCacheConfig } {
    const [t, ms, fade, os_, sil, bgm, mins, jumps] = python(
        "import gen_saturn_music as g; print(json.dumps(g.TRACKS)); print(g.MIN_SECONDS); " +
        "print(json.dumps([g.jump_fade_ms(p) for _, p, _ in g.TRACKS])); " +
        "print(json.dumps(g.ONESHOTS)); print(g.ONESHOT_SILENCE); print(g.PSP_BGM); " +
        "print(json.dumps([g.min_seconds(p) for _, p, _ in g.TRACKS])); " +
        "print(json.dumps([list(g.JUMP.get(p, ())) for _, p, _ in g.TRACKS]))").split("\n");
    const bgmPsp = PSP_RES + path.relative(path.join(ROOT, "disks/psp"), bgm);
    return {
        tracks: JSON.parse(t).map(([name, pcm, gain]: [string, string, number], i: number) => {
            const tr: MusicTrack = { name, pcm, gain, fadeMs: JSON.parse(fade)[i] };
            if (JSON.parse(mins)[i] !== Number(ms)) {
                tr.minSeconds = JSON.parse(mins)[i];
            }
            if (JSON.parse(jumps)[i].length) {
                tr.jump = JSON.parse(jumps)[i];
            }
            return tr;
        }),
        minSeconds: Number(ms),
        songs: JSON.parse(os_).map(([, at3, gain]: [string, string, number]) => ({
            stream: at3, psp: bgmPsp + "/" + at3, gain: python("print(repr(" + gain + "))"), silence: Number(sil),
        })),
        cache: JSON.parse(fs.readFileSync(path.join(ROOT, "build/us/mod_xa_cache.json"), "utf8")),
    };
}

// the dub lines the build used (build/us/{psp,jp}_dub/dub.json and each
// line's meta json: its source and gain), once per encoded stream
function dubStreams(): { streams: DubStream[]; built: Map<string, string> } {
    const streams: DubStream[] = [];
    const built = new Map<string, string>(); // stream -> the build's .xa
    for (const [set, dir] of [["en", "build/us/psp_dub"], ["jp", "build/us/jp_dub"]]) {
        const dub = JSON.parse(fs.readFileSync(path.join(ROOT, dir, "dub.json"), "utf8"));
        const seen = new Set<string>();
        for (const e of [...Object.values(dub.replace), ...dub.extra] as { xa: string }[]) {
            if (seen.has(e.xa)) {
                continue;
            }
            seen.add(e.xa);
            const meta = JSON.parse(fs.readFileSync(e.xa.replace(/\.xa$/, ".json"), "utf8"));
            let src: DubStream["src"];
            const sat = /sat_([0-9A-F]+)\.src\.wav$/.exec(meta.src);
            if (sat) {
                src = { saturn: parseInt(sat[1], 16) };
            } else if (meta.src.startsWith("disks/psp/")) {
                src = { psp: PSP_RES + meta.src.slice("disks/psp/".length) };
            } else {
                throw new Error("dub source not on a disc: " + meta.src);
            }
            const stream = set + "/" + meta.name;
            streams.push({ stream, src, gain: meta.gain });
            built.set(stream, e.xa);
        }
    }
    return { streams, built };
}

async function main(): Promise<void> {
    const [full, us, sat, psp, out] = process.argv.slice(2);
    fs.mkdirSync(out, { recursive: true });
    const img = new Uint8Array(fs.readFileSync(full));
    const iso = await IsoFs.open(fileSource(full));
    const spans = [];
    // the file converters, run here from the disc images as the builder runs
    // them: each file must come out as the build made it
    const usSrc = fileSource(us);
    const discs = { ps1: usSrc, ps1Fs: await IsoFs.open(usSrc), saturn: await IsoFs.open(fileSource(sat)),
                    psp: await IsoFs.open(fileSource(psp)), out: iso };
    const sfx = JSON.parse(execFileSync(path.join(ROOT, ".venv/bin/python"),
        [path.join(ROOT, "mods/sotn-ultimate/tools/builder/node/sfx_manifest.py")], { cwd: ROOT, encoding: "utf8" }));
    const sfxCfg = sfxConfig([...new Set([...marCfgIds(), ...cenCfgIds(), ...cenpCfgIds(), ...stageCfgIds(), 0x719, 0x7D1, 0x79E, 0x7A0, 0x7A1])]);
    const ric2Syms = ric2SymsOf();
    const rumble = JSON.parse(python("import gen_sfx_rumble as R; print(json.dumps(R.config()))"));
    const music = musicConfig();
    const charBanks = charBanksConfig();
    const partial = { bestiaryBits: bestiaryBits(), gruntNotes: gruntNotes(), sfx, sfxCfg, ric2Syms, rumble,
                      music, charBanks } as unknown as Manifest;
    // where each file / part span is, and its bytes in the build
    const parts = partsOf(charBanks.sectors);
    const fileSpans: { path: string; part?: string; lba: number; size: number; gen: string; data: Uint8Array }[] = [];
    for (const [p, gen] of FILE_SPANS) {
        const e = await iso.lookup(p);
        fileSpans.push({ path: p, lba: e.lba, size: e.size, gen, data: await iso.readFile(p) });
    }
    for (const [p, part, gen] of PART_SPANS) {
        const e = await iso.lookup(p);
        const [at, n] = parts[p][part];
        const size = (n ?? Math.ceil(e.size / 2048) - at) * 2048;
        const data = (await iso.readFile(p)).slice(at * 2048, at * 2048 + size);
        if (data.length !== size) {
            throw new Error(p + " " + part + ": the part runs past the file");
        }
        fileSpans.push({ path: p, part, lba: e.lba + at, size, gen, data });
    }
    const blank = (s: { lba: number; size: number }): void => {
        for (let k = 0; k < Math.ceil(s.size / 2048); k++) {
            img.fill(0, (s.lba + k) * 2352 + 24, (s.lba + k + 1) * 2352);
        }
    };
    // the converters run on this image as the builder runs them on its hollow
    // one: every span blank, then converter by converter in the builder's
    // order (the gens' first spans), its outputs written before the next runs
    // (the ones that read the disc being built see what the builder's will)
    for (const s of fileSpans) {
        blank(s);
    }
    // HOLLOW_ALL=1: every converter mismatch listed (the build's bytes go on
    // in their place, so the later converters read what they would), then fail
    const keepGoing = process.env.HOLLOW_ALL === "1";
    const mismatches: string[] = [];
    const mismatch = (msg: string): void => {
        if (!keepGoing) {
            throw new Error(msg);
        }
        console.log("MISMATCH " + msg);
        mismatches.push(msg);
    };
    const building = { ...discs, out: await IsoFs.open({ size: img.length, read: async (o, n) => img.slice(o, o + n) }) };
    for (const gen of new Set(fileSpans.map((s) => s.gen))) {
        const [, conv] = CONVERTERS[gen];
        const made = await conv(building, partial, { audio: audioModule, satconv: satconvModule }, () => {});
        for (const s of fileSpans.filter((x) => x.gen === gen)) {
            let mine = made.get(s.part ? s.path + "#" + s.part : s.path) ?? new Uint8Array(0);
            if (s.part && mine.length < s.size) { // (a part runs to its next one: src/build.ts)
                const padded = new Uint8Array(s.size);
                padded.set(mine);
                mine = padded;
            }
            if (md5(mine) !== md5(s.data)) {
                mismatch(s.path + (s.part ? " " + s.part : "") + ": the converter " + gen
                         + " makes other bytes than the build");
                mine = s.data;
            }
            writeFile(img, s.lba, mine);
        }
    }
    for (const s of fileSpans) {
        blank(s);
        spans.push({ kind: "file", path: s.path, ...(s.part ? { part: s.part } : {}), lba: s.lba, size: s.size,
                     md5: md5(s.data), gen: s.gen });
        console.log("hollow: %s%s lba %d, %d bytes", s.path, s.part ? " " + s.part : "", s.lba, s.size);
    }
    // the PSP English script's text (psp_script.py's TEXT tokens, found in
    // the overlays that hold its copies): those bytes and their sectors'
    // EDC/ECC (from which the text could be worked out again)
    const textPlan: { tokens: string[]; files: Record<string, string> } = JSON.parse(execFileSync(
        path.join(ROOT, ".venv/bin/python"), [path.join(ROOT, "mods/sotn-ultimate/tools/builder/node/psp_text_tokens.py")],
        { cwd: ROOT, encoding: "utf8" }));
    // ... and every other Saturn / PSP byte the build took as it is (the PSP
    // Maria's and her boss fight's data, tables, art the mod reuses): the same
    // kind of runs (node/psp_copy_scan.ts), in every file the mod changed,
    // from every file of the UMD's PSPBIN and of the Saturn disc's root
    // ("sat:" names). Runs the same retail PS1 file has stay in the patch.
    const pspBin = [...(await discs.psp.listDir(PSP_RES + "PSPBIN"))].filter(([, e]) => !e.dir)
        .map(([n]) => n).sort();
    const satRoot = [...(await discs.saturn.listDir(""))].filter(([, e]) => !e.dir).map(([n]) => "sat:" + n).sort();
    // the UMD's res/ps files beside PSPBIN (PS.ELF...): "res:"
    const resRoot = [...(await discs.psp.listDir(PSP_RES.replace(/\/$/, "")))].filter(([, e]) => !e.dir)
        .map(([n]) => "res:" + n).sort();
    const corpus: Uint8Array[] = [];
    for (const n of pspBin) {
        corpus.push(await discs.psp.readFile(PSP_RES + "PSPBIN/" + n));
    }
    for (const n of satRoot) {
        corpus.push(await discs.saturn.readFile(n.slice(4)));
    }
    for (const n of resRoot) {
        corpus.push(await discs.psp.readFile(PSP_RES + n.slice(4)));
    }
    const corpusNames = [...pspBin, ...satRoot, ...resRoot];
    const finder = new PspTextFinder(corpus.slice(0, pspBin.length)); // the script text: the UMD's
    const tokens = new Set(textPlan.tokens);
    const usFs = discs.ps1Fs;
    const changed: string[] = [];
    const walkDisc = async (dir: string): Promise<void> => {
        for (const [n, e] of await iso.listDir(dir)) {
            const p = dir ? dir + "/" + n : n;
            if (e.dir) {
                await walkDisc(p);
            } else if (!p.startsWith("SD/XA_STR1")) {
                let retail: Uint8Array | null = null;
                try {
                    retail = await usFs.readFile(p);
                } catch {
                    // a new file
                }
                if (!retail || md5(retail) !== md5(await iso.readFile(p))) {
                    changed.push(p);
                }
            }
        }
    };
    await walkDisc("");
    let textBytes = 0;
    let copyBytes = 0;
    for (const p of [...new Set([...Object.keys(textPlan.files), ...changed])].sort()) {
        const e = await iso.lookup(p);
        const data = await iso.readFile(p);
        let runs = p in textPlan.files ? finder.find(data, tokens) : [];
        if (changed.includes(p)) {
            const covered = new Uint8Array(data.length);
            for (const [dst, , , n] of runs) {
                covered.fill(1, dst, dst + n);
            }
            let retail: Buffer | null = null;
            try {
                retail = Buffer.from(await usFs.readFile(p));
            } catch {
                // a new file
            }
            const copies = findPspCopies(data, corpus, covered).filter(([dst, , , n]) =>
                !retail || retail.indexOf(data.subarray(dst, dst + n)) < 0);
            copyBytes += copies.reduce((s, r) => s + r[3], 0);
            runs = [...runs, ...copies].sort((a, b) => a[0] - b[0]);
        }
        if (!runs.length) {
            continue;
        }
        const text = pspTextBytes(runs, corpus);
        const sectors = new Set<number>();
        for (const [dst, , , n] of runs) {
            for (let k = 0; k < n; k++) {
                const at = dst + k;
                img[(e.lba + Math.floor(at / 2048)) * 2352 + 24 + (at % 2048)] = 0;
            }
            const [a, b] = runSectors(dst, n);
            for (let s = a; s <= b; s++) {
                sectors.add(s);
            }
        }
        for (const s of sectors) {
            img.fill(0, (e.lba + s) * 2352 + 24 + 2048, (e.lba + s + 1) * 2352);
        }
        spans.push({ kind: "text", path: p, lba: e.lba, size: text.length, md5: md5(text), gen: "psp_text", runs });
        textBytes += text.length;
    }
    console.log("hollow: PSP script text and copied PSP data, %d bytes (%d of them copied data)", textBytes, copyBytes);

    // generated data arrays compiled into disc files (node/array_spans.ts),
    // for the generators the builder has a converter for: each converter
    // must make every array as the build compiled it
    const arraySpans = [];
    // where a self-describing key is in its file: "r_<hex>" an offset,
    // "symbol[+0xOFF]" through the file's link map
    const symCache = new Map<string, Map<string, number[]>>();
    const selfOffset = (file: string, name: string): number | undefined => {
        const r = /^r_([0-9a-f]+)$/.exec(name);
        if (r) {
            return parseInt(r[1], 16);
        }
        const lm = SELF_MAPS[file];
        if (!lm) {
            return undefined;
        }
        if (!symCache.has(lm[0])) {
            symCache.set(lm[0], symbolAddresses(path.join(ROOT, lm[0]), ROOT));
        }
        const [sym, off] = name.split("+");
        const a = symCache.get(lm[0])!.get(sym);
        return a && a.length === 1 ? a[0] - lm[1] + (off ? parseInt(off, 16) : 0) : undefined;
    };
    // ... and fixed ranges: the Saturn equipment icons and palettes in DRA.BIN
    {
        const e = await iso.lookup("DRA.BIN");
        const dra = await iso.readFile("DRA.BIN");
        const ranges = [...ICONS.map((s) => ["icon_" + s, DRA_GFX_EQUIP_ICON + s * ICON_BYTES, ICON_BYTES] as const),
                        ...PALETTES.map(([s]) => ["pal_" + s, DRA_PAL_EQUIP_ICON + s * PAL_BYTES, PAL_BYTES] as const)];
        for (const [name, offset, size] of ranges) {
            const bytes = dra.slice(offset, offset + size);
            arraySpans.push({ kind: "array", path: "DRA.BIN", name, lba: e.lba, offset, size, md5: md5(bytes),
                              gen: "saturn_icons", bytes });
        }
    }
    // ... and the PS1 tilemaps the Saturn room links edit in place (where: the
    // port's own result, checked against the converter below)
    {
        const r = await buildPrsLinks((p) => discs.saturn.readFile(p), (p) => discs.ps1Fs.readFile(p));
        for (const [, ed] of r.tilemapEdits) {
            const e = await iso.lookup(ed.overlay);
            const file = await iso.readFile(ed.overlay);
            const size = r.binaries.get([...r.tilemapEdits].find(([, x]) => x === ed)![0])!.length;
            const bytes = file.slice(ed.offset, ed.offset + size);
            arraySpans.push({ kind: "array", path: ed.overlay, name: ed.name, lba: e.lba, offset: ed.offset, size,
                              md5: md5(bytes), gen: "prs_links", bytes });
        }
    }
    for (const src of ARRAY_SOURCES.filter((s) => s.gen in CONVERTERS)) {
        const e = await iso.lookup(src.disc);
        const arrays = locateArrays(src, await iso.readFile(src.disc));
        for (const a of arrays) {
            arraySpans.push({ kind: "array", path: src.disc, name: a.name, lba: e.lba, offset: a.offset,
                              size: a.bytes.length, md5: md5(a.bytes), gen: src.gen, bytes: a.bytes });
        }
    }
    // ... and the self-describing converters' outputs found on the disc as
    // they are (src/build.ts): at their symbol, struct part or offset
    for (const gen of SELF_GENS) {
        const [, conv] = CONVERTERS[gen];
        const got = await conv(discs, { ...partial, spans: [] } as unknown as Manifest,
                               { audio: audioModule, satconv: satconvModule }, () => {});
        let found = 0;
        let missed = 0;
        for (const [key, bytes] of got) {
            const [file, name] = key.split("@");
            const disc = file.split("#")[0];
            const e = await iso.lookup(disc);
            const data = await iso.readFile(disc);
            const at = selfOffset(file, name);
            if (at === undefined || at + bytes.length > data.length || !bytes.every((v, i) => data[at + i] === v)) {
                missed++;
                continue;
            }
            found++;
            arraySpans.push({ kind: "array", path: disc, name, key, lba: e.lba, offset: at, size: bytes.length,
                              md5: md5(bytes), gen, bytes });
        }
        console.log("hollow: %s: %d of %d outputs found on the disc", gen, found, found + missed);
    }
    const arrayGens = new Set(arraySpans.map((s) => s.gen));
    for (const gen of arrayGens) {
        const spansOf = arraySpans.filter((s) => s.gen === gen);
        const [, conv] = CONVERTERS[gen];
        const got = await conv(discs, { ...partial, spans: spansOf } as unknown as Manifest, { audio: audioModule, satconv: satconvModule }, () => {});
        let bytes = 0;
        for (const s of spansOf) {
            const mine = got.get(s.key ?? s.path + "@" + s.name);
            if (!mine || md5(mine) !== s.md5) {
                mismatch(s.path + " " + s.name + ": the converter " + gen + " makes other bytes than the build");
            }
            const touched = new Set<number>();
            for (let k = 0; k < s.size; k++) {
                const at = s.offset + k;
                img[(s.lba + Math.floor(at / 2048)) * 2352 + 24 + (at % 2048)] = 0;
                touched.add(Math.floor(at / 2048));
            }
            for (const t of touched) {
                img.fill(0, (s.lba + t) * 2352 + 24 + 2048, (s.lba + t + 1) * 2352);
            }
            bytes += s.size;
            const { bytes: _b, ...span } = s;
            spans.push(span);
        }
        console.log("hollow: %s, %d arrays, %d bytes", gen, spansOf.length, bytes);
    }

    const xa = await iso.lookup("SD/XA_STR1.");
    const fd = fs.openSync(full, "r");
    const index = new XaIndex(fd, xa.lba, Math.ceil(xa.size / 2048));
    const taken = new Set<number>();
    const saturn = await IsoFs.open(fileSource(sat));
    const pspFs = await IsoFs.open(fileSource(psp));
    const a = await audioModule();
    // a stream's place on the disc; placed streams are kept for the second
    // pass (morePlaces), which finds their other copies
    const placed: [string, string, Uint8Array][] = [];
    const placeOnce = (name: string, gen: string, stream: Uint8Array, at: number[]): void => {
        for (const i of at) {
            taken.add(i);
            img.fill(0, (xa.lba + i) * 2352 + 24, (xa.lba + i + 1) * 2352);
        }
        spans.push({ kind: "xa", stream: name, size: stream.length, md5: md5(stream), gen, runs: toRuns(at) });
    };
    const hollowStream = (name: string, gen: string, stream: Uint8Array): number => {
        const at = index.place(stream, taken);
        placeOnce(name, gen, stream, at);
        placed.push([name, gen, stream]);
        return at.length;
    };
    // repack_xa.py writes a line once per voice config that plays it: every
    // other copy of a placed stream is its own span of the same stream (after
    // every stream has its first place: copies must not take another's sectors)
    const morePlaces = (): number => {
        let n = 0;
        for (const [name, gen, stream] of placed) {
            for (let copy = 1; copy < 8; copy++) {
                let at: number[];
                try {
                    at = index.place(stream, new Set(taken));
                } catch {
                    break;
                }
                placeOnce(name, gen, stream, at);
                n++;
            }
        }
        return n;
    };

    for (const t of music.tracks) {
        const n = hollowStream(t.pcm, "saturn_music", await encodeSaturnTrack(saturn, a, t, music.minSeconds));
        console.log("hollow: %s %s, %d sectors", t.name, t.pcm, n);
    }
    for (const s of music.songs) {
        const n = hollowStream(s.stream, "psp_song", encodeSong(a, await pspFs.readFile(s.psp), Number(s.gain), s.silence).xa);
        console.log("hollow: song %s, %d sectors", s.stream, n);
    }
    const dub = dubStreams();
    // a fresh module, as the builder does per converter: satxa's enc keeps
    // its buffers (a process each in the original CLI), ~50 MB a track
    let av = await audioModule();
    const zero = await saturn.readFile("0.BIN");
    const sdf0 = await saturn.readFile("SD/SDF0.PCM");
    let lines = 0;
    let sectors = 0;
    for (const s of dub.streams) {
        if (lines > 0 && lines % VOICES_PER_MODULE === 0) {
            av = await audioModule(); // as the builder (src/build.ts)
        }
        const src = "psp" in s.src ? await pspFs.readFile(s.src.psp)
            : makeWav(saturnClip(zero, sdf0, s.src.saturn), SATURN_VOICE_RATE);
        let stream: Uint8Array;
        try {
            stream = encodeVoice(av, src, Number(s.gain)).xa;
        } catch (e) {
            throw new Error(s.stream + " (" + JSON.stringify(s.src) + ", " + src.length + " bytes): " + e);
        }
        // the build's encode (psp_dub.py through node/audio_cli.ts) from disks/
        if (md5(stream) !== md5(new Uint8Array(fs.readFileSync(dub.built.get(s.stream)!)))) {
            throw new Error(s.stream + ": the disc-image encode differs from the build's");
        }
        sectors += hollowStream(s.stream, "psp_dub", stream);
        lines++;
    }
    console.log("hollow: dub, %d lines, %d sectors", lines, sectors);
    console.log("hollow: %d more copies of placed streams", morePlaces());

    // the PS1's voices repack_xa.py made mono: the remaining XA_STR1 sectors
    // that are neither blank nor retail ones, made from two retail sectors
    {
        const usImg = new Uint8Array(fs.readFileSync(us));
        const rx = await discs.ps1Fs.lookup("SD/XA_STR1.");
        const rCount = Math.ceil(rx.size / 2048);
        const retailXa = new Set<string>();
        for (let s = 0; s < rCount; s++) {
            const o = (rx.lba + s) * 2352 + 24;
            retailXa.add(md5(usImg.subarray(o, o + 2304)));
        }
        const other: number[] = [];
        for (let s = 0; s < Math.ceil(xa.size / 2048); s++) {
            const o = (xa.lba + s) * 2352 + 24;
            const a = img.subarray(o, o + 2304);
            if (!a.every((v) => v === 0) && !retailXa.has(md5(a))) {
                other.push(s);
            }
        }
        const runs = findMonoRuns(img, xa.lba, other, usImg, rx.lba, rCount);
        const payload = new Uint8Array(runs.length * MONO_PAYLOAD);
        runs.forEach(([at], i) => {
            const o = (xa.lba + at) * 2352;
            payload.set(img.subarray(o + 24, o + 24 + MONO_PAYLOAD), i * MONO_PAYLOAD);
            img.fill(0, o + 24, o + 2352);
        });
        spans.push({ kind: "xamono", size: payload.length, md5: md5(payload), gen: "xa_mono", runs });
        console.log("hollow: PS1 voices made mono, %d of %d sectors (the rest: %d)", runs.length, other.length,
                    other.length - runs.length);
    }

    // a last sweep: Saturn / PSP runs still on the hollow image as they are
    // (bytes the copies above didn't take: a run cut where an array was
    // blanked, art the build recompressed as the PSP has it...), up to the
    // bytes other spans blanked (written later, they stay theirs)
    {
        const fileBytes = (lba: number, size: number): Uint8Array => {
            const d = new Uint8Array(size);
            for (let o = 0; o < size; o += 2048) {
                const s = (lba + o / 2048) * 2352 + 24;
                d.set(img.subarray(s, s + Math.min(2048, size - o)), o);
            }
            return d;
        };
        let swept = 0;
        for (const p of changed) {
            const e = await iso.lookup(p);
            const fullData = await iso.readFile(p);
            const h = fileBytes(e.lba, e.size);
            const covered = new Uint8Array(h.length);
            for (let i = 0; i < h.length; i++) {
                covered[i] = h[i] === 0 && fullData[i] !== 0 ? 1 : 0;
            }
            let retail: Buffer | null = null;
            try {
                retail = Buffer.from(await usFs.readFile(p));
            } catch {
                // a new file
            }
            const runs = findPspCopies(h, corpus, covered).filter(([dst, , , n]) =>
                !retail || retail.indexOf(h.subarray(dst, dst + n)) < 0);
            if (!runs.length) {
                continue;
            }
            const text = pspTextBytes(runs, corpus);
            const sectors = new Set<number>();
            for (const [dst, , , n] of runs) {
                for (let k = 0; k < n; k++) {
                    const at = dst + k;
                    img[(e.lba + Math.floor(at / 2048)) * 2352 + 24 + (at % 2048)] = 0;
                }
                const [a, b] = runSectors(dst, n);
                for (let s = a; s <= b; s++) {
                    sectors.add(s);
                }
            }
            for (const s of sectors) {
                img.fill(0, (e.lba + s) * 2352 + 24 + 2048, (e.lba + s + 1) * 2352);
            }
            spans.push({ kind: "text", path: p, key: p + "#sweep", lba: e.lba, size: text.length, md5: md5(text),
                         gen: "psp_text", runs });
            swept += text.length;
        }
        console.log("hollow: last sweep, %d more bytes copied from the discs", swept);
    }


    // the Japanese dub's area banners (jp_banners.py): each area's picture in
    // its slot of the banner files in BIN/ARC_F2.BIN (the builder's
    // src/jp_banners.ts makes them from the player's US and Saturn discs)
    {
        const pics = await buildJpBanners({ us: (p) => discs.ps1Fs.readFile(p), saturn: (p) => discs.saturn.readFile(p) });
        const e = await iso.lookup("BIN/ARC_F2.BIN");
        const arc = Buffer.from(await iso.readFile("BIN/ARC_F2.BIN"));
        const jpb = fs.readFileSync(path.join(ROOT, "build/us/mod/jpb/JPB.BIN"));
        const base = arc.indexOf(jpb.subarray(0, 0x800));
        if (base < 0 || !arc.subarray(base, base + jpb.length).equals(jpb)) {
            throw new Error("hollow: JPB.BIN is not in BIN/ARC_F2.BIN");
        }
        let n = 0;
        for (const [k, pic] of pics) {
            const at = jpb.indexOf(Buffer.from(pic));
            if (at < 0) {
                throw new Error("hollow: the builder's " + k + " banner differs from the build's");
            }
            const offset = base + at;
            for (let i = 0; i < pic.length; i++) {
                const o = offset + i;
                img[(e.lba + Math.floor(o / 2048)) * 2352 + 24 + (o % 2048)] = 0;
            }
            const [a, b] = runSectors(offset, pic.length);
            for (let s = a; s <= b; s++) {
                img.fill(0, (e.lba + s) * 2352 + 24 + 2048, (e.lba + s + 1) * 2352);
            }
            spans.push({ kind: "array", path: "BIN/ARC_F2.BIN", name: k, key: k, lba: e.lba, offset,
                         size: pic.length, md5: md5(pic), gen: "jp_banners" });
            n += pic.length;
        }
        console.log("hollow: the Japanese dub's banners, %d pictures, %d bytes", pics.size, n);
    }

    // the Screen "Full" copies (gen_fullscreen_stages.py): FS_<A>.BIN /
    // FF_<A>.BIN are the area's file / tileset with paul_met's and our
    // tiles written in; BIN/FS.BIN holds the variants' copies (BO6RIC2,
    // CENP) and the live switch's records (Classic and Full halfwords of
    // the area files). Where they repeat bytes this patch blanks in their
    // sources (Saturn / PSP data the converters make), they are blanked too
    // and the builder copies them from the files it made (gen out_copies,
    // last: every source is finished by then): runs [offset, source index,
    // offset there, length]. Only the copies' own changes stay.
    const outFiles: string[] = [];
    {
        const fileBytes = (lba: number, size: number): Uint8Array => {
            const d = new Uint8Array(size);
            for (let o = 0; o < size; o += 2048) {
                const s = (lba + o / 2048) * 2352 + 24;
                d.set(img.subarray(s, s + Math.min(2048, size - o)), o);
            }
            return d;
        };
        // a file's real bytes, its hollow ones, and which bytes the patch blanks
        const info = new Map<string, { lba: number; real: Uint8Array; hollow: Uint8Array; masked: Uint8Array; any: boolean }>();
        const fileInfo = async (p: string) => {
            let r = info.get(p);
            if (!r) {
                const e = await iso.lookup(p);
                const real = await iso.readFile(p);
                const hollow = fileBytes(e.lba, e.size);
                const masked = new Uint8Array(real.length);
                let any = false;
                for (let i = 0; i < real.length; i++) {
                    if (real[i] !== hollow[i]) {
                        masked[i] = 1;
                        any = true;
                    }
                }
                r = { lba: e.lba, real, hollow, masked, any };
                info.set(p, r);
            }
            return r;
        };
        const srcIndex = (p: string): number => {
            let i = outFiles.indexOf(p);
            if (i < 0) {
                i = outFiles.length;
                outFiles.push(p);
            }
            return i;
        };
        // T[t0 + k] from S[s0 + k], k < n: the stretches of equal bytes (not
        // already blanked in T) that hold a byte the patch blanks in S
        type Info = Awaited<ReturnType<typeof fileInfo>>;
        const aligned = (T: Info, S: Info, sp: string, t0: number, s0: number, n: number, runs: TextRun[]): void => {
            n = Math.min(n, T.real.length - t0, S.real.length - s0);
            let k = 0;
            while (k < n) {
                const eq = (j: number): boolean => T.real[t0 + j] === S.real[s0 + j] && T.real[t0 + j] === T.hollow[t0 + j];
                if (!eq(k)) {
                    k++;
                    continue;
                }
                const a = k;
                let m = false;
                while (k < n && eq(k)) {
                    m ||= S.masked[s0 + k] === 1;
                    k++;
                }
                if (m) {
                    runs.push([t0 + a, srcIndex(sp), s0 + a, k - a]);
                }
            }
        };
        // what the copy's recipe moved (gen_fullscreen_stages.py copyrow: a row
        // of tile ids; palette / shade: a new palette from the area's colours;
        // FS.BIN: the Full halves of the switch's records): T[t0 + k], k < n,
        // where it differs from S at the same offset, from wherever S holds
        // those bytes blanked (halfwords; zero ones are no data). So the
        // patch keeps where the bytes come from, not the bytes.
        const index = new Map<Info, Map<number, number[]>>();
        const halves = (S: Info): Map<number, number[]> => {
            let ix = index.get(S);
            if (!ix) {
                ix = new Map();
                for (let o = 0; o + 2 <= S.real.length; o += 2) {
                    const v = S.real[o] | (S.real[o + 1] << 8);
                    if (v && (S.masked[o] || S.masked[o + 1])) {
                        let l = ix.get(v);
                        if (!l) {
                            ix.set(v, (l = []));
                        }
                        l.push(o);
                    }
                }
                index.set(S, ix);
            }
            return ix;
        };
        let moved = 0;
        const elsewhere = (T: Info, S: Info, sp: string, t0: number, s0: number, n: number, runs: TextRun[]): void => {
            n = Math.min(n, T.real.length - t0);
            const taken = new Uint8Array(n);
            for (const [d, , , m] of runs) {
                for (let k = Math.max(d, t0); k < Math.min(d + m, t0 + n); k++) {
                    taken[k - t0] = 1;
                }
            }
            const free = (k: number): boolean => k < n && !taken[k] && T.real[t0 + k] === T.hollow[t0 + k];
            const ix = halves(S);
            let k = 0;
            while (k + 2 <= n) {
                const at = t0 + k;
                const v = T.real[at] | (T.real[at + 1] << 8);
                const same = s0 + k + 1 < S.real.length && S.real[s0 + k] === T.real[at] && S.real[s0 + k + 1] === T.real[at + 1];
                const l = v && !same && free(k) && free(k + 1) ? ix.get(v) : undefined;
                if (!l) {
                    k += 2;
                    continue;
                }
                let best = -1;
                let len = 0;
                for (const o of l.length > 256 ? l.slice(0, 256) : l) {
                    let m = 0;
                    while (free(k + m) && o + m < S.real.length && S.real[o + m] === T.real[at + m]) {
                        m++;
                    }
                    m &= ~1;
                    if (m > len) {
                        best = o;
                        len = m;
                    }
                }
                runs.push([at, srcIndex(sp), best, len]);
                for (let j = 0; j < len; j++) {
                    taken[k + j] = 1;
                }
                moved += len;
                k += len;
            }
        };
        const blankRuns = (T: Info, p: string, runs: TextRun[], what: string): void => {
            if (!runs.length) {
                return;
            }
            runs.sort((a, b) => a[0] - b[0]);
            const text = new Uint8Array(runs.reduce((s, r) => s + r[3], 0));
            let o = 0;
            const sectors = new Set<number>();
            for (const [dst, , , n] of runs) {
                text.set(T.real.subarray(dst, dst + n), o);
                o += n;
                for (let k = 0; k < n; k++) {
                    const at = dst + k;
                    img[(T.lba + Math.floor(at / 2048)) * 2352 + 24 + (at % 2048)] = 0;
                }
                const [a, b] = runSectors(dst, n);
                for (let s = a; s <= b; s++) {
                    sectors.add(s);
                }
            }
            for (const s of sectors) {
                img.fill(0, (T.lba + s) * 2352 + 24 + 2048, (T.lba + s + 1) * 2352);
            }
            spans.push({ kind: "text", path: p, key: p + "#copy", lba: T.lba, size: text.length, md5: md5(text),
                         gen: "out_copies", runs });
            console.log("hollow: %s %s, %d bytes from the built files", p, what, text.length);
        };
        // FS_<A> / FF_<A>: the area's file / tileset, padded
        const copies: [string, string][] = [];
        const walkCopies = async (dir: string): Promise<void> => {
            for (const [n, e] of await iso.listDir(dir)) {
                const p = dir ? dir + "/" + n : n;
                const q = /^(FS|FF)_(\w+)\.BIN$/.exec(n);
                if (e.dir) {
                    await walkCopies(p);
                } else if (q) {
                    copies.push([p, dir + "/" + (q[1] === "FS" ? q[2] : "F_" + q[2]) + ".BIN"]);
                }
            }
        };
        await walkCopies("ST");
        await walkCopies("BOSS");
        // (the sources are written before the copies: a copy is no source)
        const isCopy = (p: string): boolean => copies.some(([c]) => c === p) || p === "BIN/FS.BIN";
        for (const [p, sp] of copies.sort()) {
            const S = await fileInfo(sp);
            if (!S.any) {
                continue;
            }
            const T = await fileInfo(p);
            const runs: TextRun[] = [];
            aligned(T, S, sp, 0, 0, T.real.length, runs);
            elsewhere(T, S, sp, 0, 0, T.real.length, runs);
            blankRuns(T, p, runs, "(a Full copy of " + sp + ")");
        }
        // BIN/FS.BIN: the variants at their sectors (fullscreen_stage_patches.h:
        // {address, op, Classic sector, Full sector, ...}), the switch's
        // records in their streams (fullscreen_diffs.h: {sector, stage, sectors})
        const H = path.join(ROOT, "build/us/mod/resident/");
        const fsE = await iso.lookup("BIN/FS.BIN");
        const T = await fileInfo("BIN/FS.BIN");
        const runs: TextRun[] = [];
        const byLba = new Map<number, string>();
        for (const n of ["BIN/BO6RIC2.BIN", "BIN/CENP.BIN"]) {
            byLba.set((await iso.lookup(n)).lba, n);
        }
        const seenVariant = new Set<string>();
        for (const m of fs.readFileSync(H + "fullscreen_stage_patches.h", "utf8").matchAll(
            /\{0x[0-9A-Fa-f]+, 0x[0-9A-Fa-f]+, 0x([0-9A-Fa-f]+), 0x([0-9A-Fa-f]+),/g)) {
            const sp = byLba.get(parseInt(m[1], 16));
            if (!sp || seenVariant.has(sp)) {
                continue;
            }
            seenVariant.add(sp);
            const S = await fileInfo(sp);
            const at = (parseInt(m[2], 16) - fsE.lba) * 2048;
            aligned(T, S, sp, at, 0, S.real.length, runs);
        }
        // the area files a record may come from (any that has blanked bytes)
        const areaFiles: string[] = [];
        const tilesets: string[] = [];
        for (const top of ["ST", "BOSS"]) {
            for (const [d, de] of await iso.listDir(top)) {
                if (!de.dir) {
                    continue;
                }
                for (const [n, e] of await iso.listDir(top + "/" + d)) {
                    const p = top + "/" + d + "/" + n;
                    if (e.dir || isCopy(p) || /^(FS|FF)_/.test(n)) {
                        continue;
                    }
                    if (n === d + ".BIN" && (await fileInfo(p)).any) {
                        areaFiles.push(p);
                    } else if (n === "F_" + d + ".BIN" && (await fileInfo(p)).any) {
                        tilesets.push(p);
                    }
                }
            }
        }
        const TILESET_X = [0x200, 0x220, 0x200, 0x220, 0x240, 0x260, 0x240, 0x260, 0x280, 0x2A0, 0x280,
            0x2A0, 0x2C0, 0x2E0, 0x2C0, 0x2E0, 0x300, 0x320, 0x300, 0x320, 0x340, 0x360,
            0x340, 0x360, 0x380, 0x3A0, 0x380, 0x3A0, 0x3C0, 0x3E0, 0x3C0, 0x3E0];
        let records = 0;
        for (const m of fs.readFileSync(H + "fullscreen_diffs.h", "utf8").matchAll(
            /\{0x([0-9A-Fa-f]+), 0x[0-9A-Fa-f]+, (\d+)\}/g)) {
            const first = parseInt(m[1], 16) - fsE.lba;
            for (let sec = first; sec < first + +m[2]; sec++) {
                let o = sec * 2048;
                const end = o + 2048;
                while (o + 8 <= end) {
                    const where = (T.real[o] | (T.real[o + 1] << 8) | (T.real[o + 2] << 16) | (T.real[o + 3] << 24)) >>> 0;
                    if (!where) {
                        break;
                    }
                    const n = T.real[o + 4] | (T.real[o + 5] << 8);
                    const ca = o + 8;
                    const cb = ca + 2 * n;
                    let off = -1;
                    let cands: string[] = areaFiles;
                    if (where >>> 28 === 1) {
                        const x = where & 0x3FF;
                        const y = (where >>> 10) & 0x1FF;
                        const blk = TILESET_X.findIndex((bx, i) =>
                            bx <= x && x < bx + 0x20 && ((i & 2) !== 0) === (y >= 0x80));
                        off = blk * 0x2000 + (y & 0x7F) * 64 + (x - TILESET_X[blk]) * 2;
                        cands = tilesets;
                    } else {
                        off = where - 0x80180000;
                    }
                    for (const sp of cands) {
                        const S = await fileInfo(sp);
                        if (off < 0 || off + 2 * n > S.real.length) {
                            continue;
                        }
                        let same = true;
                        for (let k = 0; k < 2 * n && same; k++) {
                            same = S.real[off + k] === T.real[ca + k];
                        }
                        if (same) {
                            aligned(T, S, sp, ca, off, 2 * n, runs);
                            aligned(T, S, sp, cb, off, 2 * n, runs);
                            elsewhere(T, S, sp, cb, off, 2 * n, runs);
                            records++;
                            break;
                        }
                    }
                    o = cb + 2 * n;
                }
            }
        }
        blankRuns(T, "BIN/FS.BIN", runs, "(variants, " + records + " switch records)");
        console.log("hollow: %d bytes the Full recipes moved, from where their sources hold them", moved);
    }

    const hollow = path.join(out, "hollow.bin");
    fs.writeFileSync(hollow, img);
    const name = "SOTN Ultimate (PS1 Version) v1.6";
    const patch = path.join(out, name + ".builder.xdelta");
    const usSize = fs.statSync(us).size;
    execFileSync("xdelta3", ["-e", "-f", "-9", "-S", "none", "-B", String(usSize), "-s", us, hollow, patch]);
    const manifest = {
        name,
        source: { size: usSize, md5: md5(new Uint8Array(fs.readFileSync(us))) },
        hollow: { md5: md5(img) },
        target: { size: img.length, md5: md5(new Uint8Array(fs.readFileSync(full))) },
        xaLba: xa.lba,
        spans,
        bestiaryBits: partial.bestiaryBits,
        gruntNotes: partial.gruntNotes,
        sfx,
        sfxCfg,
        ric2Syms,
        rumble,
        pspText: { files: corpusNames },
        outCopies: { files: outFiles },
        music: { tracks: music.tracks, minSeconds: music.minSeconds, cache: music.cache },
        charBanks,
        dub: dub.streams,
        songs: music.songs,
    };
    if (mismatches.length) {
        throw new Error(mismatches.length + " converter mismatches (HOLLOW_ALL): see MISMATCH lines");
    }
    fs.writeFileSync(path.join(out, "manifest.json"), JSON.stringify(manifest));
    fs.rmSync(hollow);
    console.log("patch: %s (%d bytes)", patch, fs.statSync(patch).size);
    console.log("target md5 %s, hollow md5 %s", manifest.target.md5, manifest.hollow.md5);
}

if (import.meta.main) {
    await main();
}
