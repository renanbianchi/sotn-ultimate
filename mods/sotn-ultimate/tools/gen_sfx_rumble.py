#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""SOTN Ultimate: DualShock rumble patterns from the game's own sounds
(build/us/mod/resident/rumble_sfx.h, compiled into the resident module by
mods/sotn-ultimate/tools/build_resident.sh; src/input/rumble.c plays them).

Nothing here is game data: the patterns are worked out at build time from the
banks on the disc being built (and by the release builder from the player's
discs: builder/src/sfx_rumble.ts, the same steps, checked byte for byte by
builder/node/test_sfx_rumble.ts). The repo keeps only this method and its
thresholds. See mods/sotn-ultimate/docs/rumble.md.

Per sound id and per bank it can play from (a "context": the common bank,
each player's bank, each familiar's, each stage's): render what the game keys
(the sample decoded, played at the note's pitch, shaped by the tone's ADSR
and scaled by the entry / tone / program / bank volumes; a script id's notes
at their frames), measure it at 60 Hz and decide:
- voices never rumble: ids whose decomp name is a voice (VOICE_NAMES), the
  Saturn Maria's voice ids, and every tone the PSP dub re-voices (the tone's
  sample or volume differs between a bank and its PSP-dub copy: those are the
  player grunts and the bosses' / enemies' / familiars' voices); UI sounds
  (UI_NAMES) neither
- held sounds (a looping sample still sounding at the end of the render),
  tonal ones (periodicity >= H_VOICE, unless low and heavy: a thud), thin
  high ones and quiet ones do not rumble
- the rest: the large motor follows the sound's level (weighted by its low
  frequency share, strongest at the attack), the small motor marks a sharp
  attack. Patterns: 1 byte a step (level 4 bits | small 1 bit | frames-1 3
  bits), 0 ends.

Every calculation is integer or plain IEEE double + - * / sqrt in a fixed
order, so the TypeScript port gives the same bytes.

Usage: gen_sfx_rumble.py [out.h]      (default build/us/mod/resident/rumble_sfx.h)
       gen_sfx_rumble.py --config     (the code-derived settings, JSON: the
                                       release builder's manifest carries them)
"""
import glob
import json
import math
import os
import re
import struct
import sys

import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../.."))
OUT = os.path.join(ROOT, "build/us/mod/resident/rumble_sfx.h")
SECTOR = 2048

# ---- thresholds (tune by feel; the TypeScript port reads them from the config) ----
TUNING = {
    "renderFrames": 60,     # frames rendered per note (1 s)
    "maxFrames": 40,        # pattern length cap (0.67 s)
    "lfHz": 300,            # the "weight" band (two box filters: -3 dB near 0.7 x this)
    "level0": 0.063,        # peak level (full scale 1) where strength starts (-24 dBFS)
    "level1": 0.5,          # ... and where it is full (-6 dBFS)
    "minScore": 0.30,       # strength * weight needed to rumble at all
    "weightFloor": 0.35,    # weight of a sound with no low end (a loud clang buzzes a little)
    "weightLf": 0.35,       # low-frequency share that counts as fully heavy
    "hVoice": 0.55,         # periodicity from which a sound is tonal (voice, chime, jingle)
    "thudHz": 200,          # ... unless its pitch is below this and lf >= thudLf: a thud
    "thudLf": 0.4,
    "thinHz": 4000,         # brightness above this with lf < thinLf: thin (sparkles, ticks)
    "thinLf": 0.05,
    "heldRatio": 0.25,      # looped sample still at this share of its peak at the end: held
    "bigMin": 0x50,         # large motor floor (it barely turns below ~0x40)
    "bigCut": 0.20,         # motor share below which a frame is off
    "sustain": 0.5,         # after the attack the motor settles to this share
    "onsetDecay": 14,       # ... by onsetDecay/15 a frame
    "smallDrop": 0.3548,    # small motor: level 6 frames after the peak <= this share (-9 dB)
    "smallFrames": 3,
}

# decomp names (include/sfx.h) that are voices: the players', the bosses' and
# the enemies' (grunts, pain, attack shouts, laughs, roars, lines)
# Sounds given a fixed pattern where the analysis gives none (the common
# bank's): the cutting weapons' hit (collision.h plays STAB_B for a hit with
# hitEffect 0x80, swords; STAB_A the Saturn Maria's stab) is a light tick the
# analysis finds too weak, so a sword's hits never rumbled while a blunt
# weapon's (WEAPON_HIT_A) did: a short light pulse, one
# frame both motors then three of the large one at level 6 (0x66)
FIXED_NAMES = {"SFX_WEAPON_STAB_A": [0x68, 0x62, 0x00], "SFX_WEAPON_STAB_B": [0x68, 0x62, 0x00]}

VOICE_NAMES = [
    r"^SFX_(UNUSED_)?VO_",
    r"_(PAIN|GRUNT|YELL|SCREAMS?|LAUGH|TAUNT|HURT|ROAR|HOWL|DELICIOUS|WHAT|WHOA|SHRIEK)(_[A-Z0-9]+)*$",
    r"_GRUNT_",
    r"^SFX_(BOSS_RIC|MEDUSA|SHAFT|UNUSED_DRACULA|UNUSED_SUCCUBUS)_ATTACK_",
    r"^SFX_DEATH_(BUT_NOW_YOU_WILL_DIE|YOURE_STRONG_INDEED)$",
]
# menu / interface sounds
UI_NAMES = [r"^SFX_(UI_|DEBUG_|MENU_)", r"_(CURSOR|NAME_ENTRY)(_|$)"]
# the Saturn Maria's voice ids (build/us/mod/mar/mar_sfx.h, gen_mar_sounds.py)
MAR_VOICE = r"^MAR_SFX_(ATK_|DEATH|HURT_|GRAB_|DIVE|FOUR|CUE|SPELL|ROAR)"

# the mod's own stages: their sources
MOD_STAGE_SRC = {
    "TE1": "mods/sotn-ultimate/src/garden/gdn", "TE2": "mods/sotn-ultimate/src/prison/prs",
    "TE3": "mods/sotn-ultimate/src/garden/rgdn", "TE4": "mods/sotn-ultimate/src/prison/rprs",
    "TE5": "mods/sotn-ultimate/src/garden/slb",
}
SERVANTS = ["SD_BAT", "SD_GHOST", "SD_FAIRY", "SD_DEVIL", "SD_SWORD", "SD_FAIR2", "SD_DEVI2"]
# context order (src/input/rumble.c RUMBLE_CTX_*)
CTX_FIXED = ["common", "alucard", "richter", "maria_prologue", "maria_sat1", "maria_sat2"] + \
    ["servant%d" % i for i in range(len(SERVANTS))] + ["cen_psp_boss"]


# =====================================================================
# the code-derived settings
# =====================================================================
def bank(vh, vh_sector=0, vb=None, vb_sector=0):
    """a bank on the disc: VH at a file's sector; VB in its own file, or
    (vb None) after the VH's sectors in the same file"""
    return {"vh": [vh, vh_sector], "vb": [vb, vb_sector] if vb else None}


def sfx_names():
    names = {}
    for ln in open(os.path.join(ROOT, "include/sfx.h")):
        m = re.search(r"/\* 0x([0-9A-Fa-f]{3}) \*/\s*(SFX_\w+)", ln)
        if m:
            names.setdefault(int(m.group(1), 16), []).append(m.group(2))
    return names


def find_mod_include(name):
    hits = sorted(glob.glob(os.path.join(ROOT, "mods/sotn-ultimate/src/**", name), recursive=True))
    return hits[0] if hits else None


def scan_ids(dirs, name2id):
    """sound ids a set of sources (with what they include) name"""
    seen, ids, todo = set(), set(), []
    for d in dirs:
        todo += sorted(glob.glob(os.path.join(ROOT, d, "*.c")) + glob.glob(os.path.join(ROOT, d, "*.h")))
    while todo:
        f = os.path.normpath(todo.pop())
        if f in seen or not os.path.exists(f):
            continue
        seen.add(f)
        t = open(f, errors="replace").read()
        for m in re.finditer(r"\b((?:MAR_)?SFX_\w+)", t):
            if m.group(1) in name2id:
                ids.add(name2id[m.group(1)])
        for m in re.finditer(r"PlaySfx\w*\(\s*(0x[0-9A-Fa-f]{3})\b", t):
            ids.add(int(m.group(1), 16))
        for m in re.finditer(r'#include\s+"([^"]+)"', t):
            inc = os.path.join(os.path.dirname(f), m.group(1))
            if not os.path.exists(inc):
                inc = find_mod_include(os.path.basename(m.group(1)))
            if inc:
                todo.append(inc)
    return ids


def stage_rows():
    """lba_stage.c's rows in the mod build: (VH_OFF token, PSP token) each"""
    rows, keep = [], [True]
    for ln in open(os.path.join(ROOT, "src/dra/lba_stage.c")):
        s = ln.strip()
        if s.startswith("#if"):
            keep.append(keep[-1] and ("MOD_ULTIMATE" in s))
            continue
        if s.startswith("#else"):
            keep[-1] = (not keep[-1]) and keep[-2]
            continue
        if s.startswith("#endif"):
            keep.pop()
            continue
        m = re.match(r"\{\s*\w+,\s*\w+,\s*\w+,\s*((?:ST|BOSS)_(\w+))_VH_OFF,.*LBA_NAMES\([^)]*,\s*(\w+)\)", s)
        if m and keep[-1]:
            rows.append((m.group(1), m.group(3)))
    return rows


def dra_symbols(names):
    out = {}
    for ln in open(os.path.join(ROOT, "build/us/dra.map")):
        m = re.match(r"\s+0x([0-9a-f]+)\s+(\w+)(\s*=.*)?\s*$", ln)
        if m and m.group(2) in names and m.group(2) not in out:
            out[m.group(2)] = int(m.group(1), 16) - 0x800A0000
    return out


def config():
    names = sfx_names()
    name2id = {n: i for i, ns in names.items() for n in ns}
    mar = {}
    mf = os.path.join(ROOT, "build/us/mod/mar/mar_sfx.h")
    for m in re.finditer(r"#define (MAR_SFX_\w+) (0x[0-9A-Fa-f]+)", open(mf).read()):
        mar[m.group(1)] = int(m.group(2), 16)
    name2id.update(mar)
    voice = sorted(i for i, ns in names.items()
                   if any(re.search(p, n) for n in ns for p in VOICE_NAMES + UI_NAMES))
    mar_voice = sorted({v for n, v in mar.items() if re.search(MAR_VOICE, n)})
    psp = {m.group(1): int(m.group(2)) for m in re.finditer(
        r"#define MOD_PSP_SFX_(\w+) (\d+)", open(os.path.join(ROOT, "src/dra/mod_psp_sfx.h")).read())}
    srv = [int(x) for x in re.search(r"#define MOD_PSP_SFX_SERVANTS \{([^}]*)\}", open(
        os.path.join(ROOT, "src/dra/mod_psp_sfx.h")).read()).group(1).split(",")]

    def ctx(name, vab, bk, pspbk=None, ids=None, exclude=()):
        return {"name": name, "vab": vab, "bank": bk, "psp": pspbk, "ids": ids, "exclude": list(exclude)}

    ctxs = [
        ctx("common", 0, bank("SD_J010.VH", 0, "SD_J010.VB")),
        ctx("alucard", 1, bank("VAB/SD_ALK.VH", 0, "VAB/SD_ALK.VB"), bank("BIN/ALK_PSP.BIN", 0)),
        ctx("richter", 1, bank("VAB/SD_RIH.VH", 0, "VAB/SD_RIH.VB"), bank("BIN/RIH_PSP.BIN", 0)),
        # vab 2 in Richter's and the PSP Maria's games: the prologue Maria's
        ctx("maria_prologue", 2, bank("VAB/SD_MAR.VH", 0, "VAB/SD_MAR.VB"), bank("BIN/RIH_PSP.BIN", 32)),
        # the Saturn Maria's two banks (BIN/MARIA_SD.BIN: VH 3 sectors, VB 29, VH 2, VB)
        ctx("maria_sat1", 1, bank("BIN/MARIA_SD.BIN", 0, "BIN/MARIA_SD.BIN", 3),
            bank("BIN/MARIA_SD_PSP.BIN", 0, "BIN/MARIA_SD_PSP.BIN", 3), exclude=mar_voice),
        ctx("maria_sat2", 2, bank("BIN/MARIA_SD.BIN", 32, "BIN/MARIA_SD.BIN", 34),
            bank("BIN/MARIA_SD_PSP.BIN", 32, "BIN/MARIA_SD_PSP.BIN", 34), exclude=mar_voice),
    ]
    for i, n in enumerate(SERVANTS):
        ids = sorted(scan_ids(["src/servant/tt_%03d" % i], name2id))
        ctxs.append(ctx("servant%d" % i, 2, bank("SERVANT/%s.VH" % n, 0, "SERVANT/%s.VB" % n),
                        bank("BIN/SFX_PSP.BIN", srv[i] - 1) if srv[i] else None, ids))
    cen_ids = sorted(scan_ids(["src/st/cen"], name2id))
    # the PSP boss Maria's CEN bank (BIN/CENP.BIN at 0xA3000; its PSP-dub copy at 0x60000)
    ctxs.append(ctx("cen_psp_boss", 3, bank("BIN/CENP.BIN", 0xA3000 // SECTOR),
                    bank("BIN/CENP.BIN", 0x60000 // SECTOR), cen_ids))
    assert [c["name"] for c in ctxs] == CTX_FIXED
    stage_map, by_bank = [], {}
    for tok, ptok in stage_rows():
        kind, x = tok.split("_", 1)
        top = "ST" if kind == "ST" else "BOSS"
        f = sorted(glob.glob(os.path.join(ROOT, "disks/us", top, x, "SD_Z*.VH")))
        if not f:
            stage_map.append(255)
            continue
        vh = os.path.relpath(f[0], os.path.join(ROOT, "disks/us"))
        if vh not in by_bank:
            dirs = [d for d in ("src/st/" + x.lower(), "src/boss/" + x.lower(), MOD_STAGE_SRC.get(x, "-"))
                    if os.path.isdir(os.path.join(ROOT, d))]
            if x == "CEN":
                # the Saturn boss Maria's PS1-dub bank: CENP.BIN at 0x81800
                pspbk = bank("BIN/CENP.BIN", 0x81800 // SECTOR)
            else:
                pspbk = bank("BIN/SFX_PSP.BIN", psp[x] - 1) if psp.get(x) else None
            if not dirs:
                stage_map.append(255)
                continue
            by_bank[vh] = len(ctxs)
            ctxs.append(ctx("stage_" + x, 3, bank(vh, 0, vh[:-1] + "B"), pspbk,
                            sorted(scan_ids(dirs, name2id))))
        stage_map.append(by_bank[vh])
    syms = dra_symbols({"g_SfxData", "g_SfxScripts"})
    return {
        "tuning": TUNING,
        "contexts": ctxs,
        "stageMap": stage_map,
        "voiceIds": voice,
        "fixed": [[name2id[n], FIXED_NAMES[n]] for n in sorted(FIXED_NAMES)],
        "dra": {"sfxData": syms["g_SfxData"], "sfxCount": 0x8E0 - 0x600, "scripts": syms["g_SfxScripts"],
                "scriptCount": 172},
    }


# =====================================================================
# the generator (builder/src/sfx_rumble.ts: the same, line for line)
# =====================================================================
class Bank:
    def __init__(self, vh, vb):
        magic = struct.unpack_from("<I", vh, 0)[0]
        assert magic == 0x56414270, hex(magic)
        self.mvol = vh[24]
        self.prog_tones = [vh[32 + p * 16] for p in range(128)]
        self.prog_vol = [vh[33 + p * 16] for p in range(128)]
        self.tones = {}
        off = 32 + 2048
        for p in range(128):
            if self.prog_tones[p] == 0:
                continue
            self.tones[p] = [vh[off + t * 32: off + t * 32 + 32] for t in range(16)]
            off += 512
        vs = struct.unpack_from("<H", vh, 22)[0]
        self.vags, pos = [b""], 0
        for i in range(1, vs + 1):
            n = struct.unpack_from("<H", vh, off + i * 2)[0] << 3
            self.vags.append(bytes(vb[pos:pos + n]))
            pos += n

    def tone(self, prog, tone):
        """(vol, center, shift, adsr1, adsr2, vag) or None"""
        tl = self.tones.get(prog)
        if tl is None or tone > 15:
            return None
        r = tl[tone]
        vag = struct.unpack_from("<h", r, 22)[0]
        if vag <= 0 or vag >= len(self.vags):
            return None
        return (r[2], r[4], r[5], struct.unpack_from("<H", r, 16)[0], struct.unpack_from("<H", r, 18)[0], vag)


def vh_length(head):
    ps = struct.unpack_from("<H", head, 18)[0]
    return 32 + 2048 + ps * 512 + 512


def load_bank(read, desc):
    f, s = desc["vh"]
    data = read(f)
    at = s * SECTOR
    n = vh_length(data[at:at + 32])
    vh = data[at:at + n]
    if desc["vb"] is None:
        vb = data[at + -(-n // SECTOR) * SECTOR:]
    else:
        vf, vs = desc["vb"]
        vb = read(vf)[vs * SECTOR:]
    return Bank(vh, vb)


def voice_tones(a, b):
    """(prog, tone) pairs whose sample or volume the PSP-dub copy b changed
    (none when b is not a copy of a: other programs, sample count or VB size)"""
    out = set()
    if a.prog_tones != b.prog_tones or len(a.vags) != len(b.vags) or \
            sum(len(v) for v in a.vags) != sum(len(v) for v in b.vags):
        return out
    for p in sorted(a.tones):
        if p not in b.tones:
            continue
        for t in range(16):
            x, y = a.tone(p, t), b.tone(p, t)
            if x is None:
                continue
            if y is None or x[0] != y[0] or a.vags[x[5]] != b.vags[y[5]]:
                out.add((p, t))
    return out


K0 = [0, 60, 115, 98, 122]
K1 = [0, 0, -52, -55, -60]


def decode(vag):
    """PS-ADPCM -> (samples, looped)"""
    out, o, oo, looped = [], 0, 0, False
    for k in range(0, len(vag) - 15, 16):
        f = min((vag[k] >> 4) & 7, 4)
        r = vag[k] & 15
        fl = vag[k + 1]
        for i in range(28):
            t = (vag[k + 2 + (i >> 1)] >> ((i & 1) * 4)) & 15
            if t >= 8:
                t -= 16
            s = ((t << 12) >> r) + ((o * K0[f] + oo * K1[f] + 32) >> 6)
            s = max(-32768, min(32767, s))
            oo, o = o, s
            out.append(s)
        if fl & 1:
            looped = (fl & 2) != 0
            break
    return out, looped


def loop_start(vag):
    """sample index of the loop start flag (0 if none)"""
    n = 0
    for k in range(0, len(vag) - 15, 16):
        if vag[k + 1] & 4:
            return n
        if vag[k + 1] & 1:
            break
        n += 28
    return 0


def adsr(a1, a2, frames):
    """SPU envelope level (0..0x7FFF) at the start of each 60 Hz frame
    (735 ticks of 44.1 kHz), the note held"""
    ar = (a1 >> 8) & 0x7F
    aexp = a1 >> 15
    dr = ((a1 >> 4) & 0xF) << 2
    sl = min(0x7FFF, ((a1 & 0xF) + 1) * 0x800)
    sr = (a2 >> 6) & 0x7F
    sexp = a2 >> 15
    sdec = (a2 >> 14) & 1
    lvl, phase, t, nxt, out = 0, 0, 0, 735, []  # (each frame: its level at its end)
    total = frames * 735
    while t < total and len(out) < frames:
        if phase == 0:
            rate, dec, ex = ar, 0, aexp
        elif phase == 1:
            rate, dec, ex = dr, 1, 1
        else:
            rate, dec, ex = sr, sdec, sexp
        sh = rate >> 2
        step = (-8 + (rate & 3)) if dec else (7 - (rate & 3))
        cyc = 1 << max(0, sh - 11)
        step = step * (1 << max(0, 11 - sh))
        if ex and not dec and lvl > 0x6000:
            cyc *= 4
        if ex and dec:
            step = (step * lvl) // 0x8000
        if phase == 2 and step == 0:
            break
        lvl = max(0, min(0x7FFF, lvl + step))
        if phase == 0 and lvl >= 0x7FFF:
            phase = 1
        elif phase == 1 and lvl <= sl:
            phase = 2
        while nxt <= t and len(out) < frames:
            out.append(lvl)
            nxt += 735
        t += cyc
    while len(out) < frames:
        out.append(lvl)
    return out


SEMI = [65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715, 131072]


def pitch(note, center, shift):
    """SPU pitch (4096 = 44.1 kHz) of a tone keyed at note"""
    total = (note - center) * 128 + shift
    octave = total // 1536
    rem = total - octave * 1536
    i = rem // 128
    q = SEMI[i] + ((SEMI[i + 1] - SEMI[i]) * (rem % 128)) // 128
    if octave >= 0:
        p = (4096 * q * (1 << octave)) // 65536
    else:
        p = (4096 * q) // (65536 * (1 << -octave))
    return max(1, min(0x3FFF, p))


class Analyser:
    def __init__(self, tuning):
        self.T = tuning
        self.dec = {}
        self.env = {}
        self.notes = {}
        self.alive = {}

    def samples(self, vag):
        k = vag
        if k not in self.dec:
            x, looped = decode(vag)
            self.dec[k] = (np.array(x, dtype=np.int64), looped, loop_start(vag))
        return self.dec[k]

    def note(self, bk, prog, tone, note, vol):
        """per-frame levels (floats) and features of one note-on, or None"""
        tn = bk.tone(prog, tone)
        if tn is None or vol <= 0:
            return None
        self.alive[id(bk)] = bk  # (keeps the bank, so its id stays its own)
        key = (id(bk), prog, tone, note, vol)
        if key in self.notes:
            return self.notes[key]
        T = self.T
        tvol, center, shift, a1, a2, vag = tn
        x, looped, ls = self.samples(bk.vags[vag])
        if len(x) == 0:
            self.notes[key] = None
            return None
        P = pitch(note, center, shift)
        F = T["renderFrames"]
        need = (F * P * 735) // 4096 + 1
        if looped and len(x) < need:
            body = x[ls:] if ls < len(x) else x[len(x) - 28:]
            reps = (need - len(x)) // len(body) + 1
            x = np.concatenate([x] + [body] * reps)
        x = x[:need]
        n = len(x)
        bounds = []
        for k in range(F + 1):
            b = (k * P * 735) // 4096
            bounds.append(min(b, n))
        nfr = 0
        while nfr < F and bounds[nfr] < n:
            nfr += 1
        sq = x * x
        csq = np.concatenate([[0], np.cumsum(sq)])
        ekey = (a1, a2)
        if ekey not in self.env:
            self.env[ekey] = adsr(a1, a2, F)
        env = self.env[ekey]
        g = (vol * tvol * bk.prog_vol[prog] * bk.mvol) / 260144641.0
        lev = []
        for k in range(nfr):
            a, b = bounds[k], bounds[k + 1]
            if b <= a:
                lev.append(0.0)
                continue
            ms = int(csq[b] - csq[a]) / (b - a)
            lev.append(((math.sqrt(ms) / 32768.0) * (env[k] / 32767.0)) * g)
        if not lev:
            self.notes[key] = None
            return None
        pk = 0
        for k in range(nfr):
            if lev[k] > lev[pk]:
                pk = k
        # the loudest 0.4 s: low-frequency share, brightness, periodicity
        f0 = max(0, pk - 3)
        a = bounds[f0]
        b = bounds[min(F, f0 + 24)]
        seg = x[a:b]
        lf, bright, H, thud, lag = 0.0, 0.0, 0.0, False, 0
        if len(seg) > 64:
            L = max(1, (443 * 44100 * P) // (1000 * 4096 * T["lfHz"]))
            c1 = np.concatenate([[0], np.cumsum(seg)])
            y1 = c1[L:] - c1[:-L]
            c2 = np.concatenate([[0], np.cumsum(y1)])
            y2 = c2[L:] - c2[:-L]
            if len(y2) > 0:
                lp = np.floor_divide(y2, L * L)
                ref = seg[2 * L - 2:]
                e = int(np.sum(ref * ref))
                if e > 0:
                    lf = int(np.sum(lp * lp)) / e
            e = int(np.sum(seg * seg))
            if e > 0:
                d = seg[1:] - seg[:-1]
                dr = int(np.sum(d * d)) / e
                bright = (((44100.0 * P) / 4096.0) * math.sqrt(dr)) / 6.283185307179586
            H, lag, D = self.periodicity(x, bounds, lev, pk, nfr, P)
            if H >= T["hVoice"] and lag > 0 and lf >= T["thudLf"] and \
                    lag * T["thudHz"] * 4096 * D > 44100 * P:
                thud = True
        held = looped and nfr == F and lev[F - 1] >= lev[pk] * T["heldRatio"]
        r = (lev, {"lf": lf, "bright": bright, "H": H, "thud": thud, "held": held, "lag": lag})
        self.notes[key] = r
        return r

    def periodicity(self, x, bounds, lev, pk, nfr, P):
        """median over up to 6 windows of the best normalised autocorrelation
        (pitch 70-1000 Hz, past its first zero crossing), on the signal summed
        in blocks of D (about 11 kHz): (H, lag of the loudest window's best, D)"""
        D = max(1, (P * 44100 + 4096 * 11025 // 2) // (4096 * 11025))
        nd = len(x) // D
        if nd < 8:
            return 0.0, 0, D
        dsig = x[:nd * D].reshape(nd, D).sum(axis=1)
        wl = (P * 44100 * 4) // (4096 * 100 * D)
        lo = max(2, (P * 44100) // (4096 * 1000 * D))
        hi = (P * 44100) // (4096 * 70 * D)
        hs, lag0 = [], 0
        if wl <= hi + 8:
            return 0.0, 0, D
        k = pk
        while k < nfr and len(hs) < 6:
            if lev[k] < lev[pk] * 0.1:
                k += 2
                continue
            s0 = bounds[k] // D
            if s0 + wl + hi > nd:
                break
            w = dsig[s0:s0 + wl + hi]
            a0 = w[:wl]
            e0 = int(np.dot(a0, a0))
            if e0 <= 0:
                k += 2
                continue
            best, bl, z = 0.0, 0, 0
            for lag in range(1, hi + 1):
                bseg = w[lag:lag + wl]
                xc = int(np.dot(a0, bseg))
                if z == 0:
                    if xc < 0:
                        z = lag
                    continue
                if lag < lo:
                    continue
                eb = int(np.dot(bseg, bseg))
                if eb <= 0:
                    continue
                r = xc / math.sqrt(float(e0) * float(eb))
                if r > best:
                    best, bl = r, lag
            if not hs:
                lag0 = bl
            hs.append(best)
            k += 2
        if not hs:
            return 0.0, 0, D
        hs.sort()
        return hs[(len(hs) - 1) // 2], lag0, D

    def pattern(self, lev, feat):
        """(reason, pattern bytes or b"")"""
        T = self.T
        pk = 0
        for k in range(len(lev)):
            if lev[k] > lev[pk]:
                pk = k
        peak = lev[pk]
        s0, s1 = math.sqrt(T["level0"]), math.sqrt(T["level1"])
        strength = (math.sqrt(peak) - s0) / (s1 - s0)
        strength = 0.0 if strength < 0 else 1.0 if strength > 1 else strength
        w = feat["lf"] / T["weightLf"]
        w = 1.0 if w > 1 else w
        weight = T["weightFloor"] + (1.0 - T["weightFloor"]) * w
        score = strength * weight
        if feat["held"]:
            return "held", b"", score
        if feat["H"] >= T["hVoice"] and not feat["thud"]:
            return "tonal", b"", score
        if feat["bright"] > T["thinHz"] and feat["lf"] < T["thinLf"]:
            return "thin", b"", score
        if score < T["minScore"]:
            return "weak", b"", score
        n = min(len(lev), T["maxFrames"])
        big, onset = [], 1.0
        sref = math.sqrt(T["level1"])
        for k in range(n):
            s = math.sqrt(lev[k]) / sref
            s = 1.0 if s > 1 else s
            s = (s * weight) * (T["sustain"] + (1.0 - T["sustain"]) * onset)
            onset = (onset * T["onsetDecay"]) / 15.0
            if s < T["bigCut"]:
                big.append(0)
            else:
                u = (s - T["bigCut"]) / (1.0 - T["bigCut"])
                u = 1.0 if u > 1 else u
                v = T["bigMin"] + int((255 - T["bigMin"]) * u)
                big.append(min(15, (v + 8) >> 4))
        while big and big[-1] == 0:
            big.pop()
        while big and big[0] == 0:
            big.pop(0)
        for k in range(1, len(big) - 1):
            if big[k] == 0 and big[k - 1] and big[k + 1]:
                big[k] = big[k - 1]
        if not big:
            return "below floor", b"", score
        after = lev[min(len(lev) - 1, pk + 6)]
        sharp = pk <= 2 and after <= peak * T["smallDrop"]
        steps = []
        for k in range(len(big)):
            sm = 1 if sharp and k < T["smallFrames"] else 0
            if steps and steps[-1][1] == big[k] and steps[-1][2] == sm and steps[-1][0] < 8:
                steps[-1][0] += 1
            else:
                steps.append([1, big[k], sm])
        out = bytes(((b & 15) << 4) | (s << 3) | (f - 1) for f, b, s in steps)
        assert 0 not in out
        return "rumble", out + b"\x00", score


def generate(cfg, read):
    """-> ({array name: (element size, values)}, report rows)"""
    T = cfg["tuning"]
    dra = read("DRA.BIN")
    d = cfg["dra"]
    sfx = []
    for i in range(d["sfxCount"]):
        o = d["sfxData"] + i * 7
        sfx.append((dra[o], dra[o + 1], dra[o + 2], dra[o + 3] & 0x7F, dra[o + 5]))
    scripts = []
    for i in range(d["scriptCount"]):
        ptr = struct.unpack_from("<I", dra, d["scripts"] + i * 4)[0]
        steps, at, t = [], ptr - 0x800A0000, 0
        if 0 <= at < len(dra):
            while len(steps) < 64 and dra[at] != 0xFF:
                vab, prog, note, tone, vol, wait = dra[at:at + 6]
                steps.append((t, vab, prog, note, tone, vol))
                t += wait + 1
                at += 6
        scripts.append(steps)
    an = Analyser(T)
    voice_ids = set(cfg["voiceIds"])
    fixed = {sid: bytes(p) for sid, p in cfg.get("fixed", [])}
    common = None
    pats, pat_at = bytearray(), {}
    keys, ctx_start, report = [], [], []
    for ci, c in enumerate(cfg["contexts"]):
        ctx_start.append(len(keys) // 3)
        bk = load_bank(read, c["bank"])
        if ci == 0:
            common = bk
        vt = voice_tones(bk, load_bank(read, c["psp"])) if c["psp"] else set()
        allow = set(c["ids"]) if c["ids"] is not None else None
        excl = voice_ids | set(c["exclude"])
        for idx in range(1, d["sfxCount"]):
            sid = 0x600 + idx
            vabid, prog, note, vol, tone = sfx[idx]
            if allow is not None and sid not in allow:
                continue
            if vabid == 9:
                if prog + 1 >= len(scripts):
                    continue
                steps = scripts[prog + 1]
                vabs = [s[1] for s in steps if s[1] in (1, 2, 3)]
                if (max(vabs) if vabs else 0) != c["vab"]:
                    continue
            elif vabid != c["vab"]:
                continue
            else:
                steps = [(0, vabid, prog, note, tone, 127)]
            if sid in excl:
                report.append((c["name"], sid, "voice/ui name", 0.0, b"", None))
                continue
            levs, best, bestpk, voiced = [], None, -1.0, False
            for t0, vab, prog_, note_, tone_, svol in steps:
                b = bk if vab == c["vab"] else common if vab == 0 else None
                if b is None:
                    continue
                if b is bk and (prog_, tone_) in vt:
                    voiced = True
                r = an.note(b, prog_, tone_, note_, (vol * svol) // 127)
                if r is None:
                    continue
                lev, feat = r
                levs.append((t0, lev))
                pk = max(lev)
                if pk > bestpk:
                    best, bestpk = feat, pk
            if voiced:
                report.append((c["name"], sid, "voice tone", 0.0, b"", None))
                continue
            if not levs:
                continue
            n = min(T["renderFrames"], max(t0 + len(lev) for t0, lev in levs))
            acc = [0.0] * n
            for t0, lev in levs:
                for k in range(len(lev)):
                    if t0 + k < n:
                        acc[t0 + k] = acc[t0 + k] + lev[k] * lev[k]
            mixed = [math.sqrt(v) for v in acc]
            why, pat, score = an.pattern(mixed, best)
            if not pat and ci == 0 and sid in fixed:
                why, pat = "fixed", fixed[sid]
            report.append((c["name"], sid, why, score, pat, best))
            if not pat:
                continue
            if pat not in pat_at:
                pat_at[pat] = len(pats)
                pats += pat
            off = pat_at[pat]
            assert off < 1 << 14 and idx < 1 << 10
            keys += [idx & 0xFF, (idx >> 8) | ((off >> 8) << 2), off & 0xFF]
    ctx_start.append(len(keys) // 3)
    arrays = {
        "g_RumbleSfxPat": (1, list(pats)),
        "g_RumbleSfxKey": (1, keys),
        "g_RumbleSfxCtx": (2, ctx_start),
        "g_RumbleSfxStage": (1, cfg["stageMap"]),
    }
    return arrays, report


def c_header(arrays):
    out = ["// Generated by mods/sotn-ultimate/tools/gen_sfx_rumble.py, do not edit",
           "// rumble patterns worked out from the sounds on the disc being built",
           "// (src/input/rumble.c reads them)"]
    types = {1: "u8", 2: "u16"}
    for name, (size, vals) in arrays.items():
        out.append("static const %s %s[] = {" % (types[size], name))
        for i in range(0, len(vals), 16):
            out.append("    " + ", ".join("0x%X" % v for v in vals[i:i + 16]) + ",")
        out.append("};")
    return "\n".join(out) + "\n"


def disc_reader():
    """a disc file as the build puts it on the disc: the mod's version in
    build/us, else the retail one"""
    def read(p):
        b = os.path.join(ROOT, "build/us", os.path.basename(p))
        return open(b if os.path.exists(b) else os.path.join(ROOT, "disks/us", p), "rb").read()
    return read


def main():
    if "--config" in sys.argv[1:]:
        print(json.dumps(config()))
        return
    out = sys.argv[1] if len(sys.argv) > 1 else OUT
    cfg = config()
    arrays, report = generate(cfg, disc_reader())
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, "w").write(c_header(arrays))
    names = sfx_names()
    with open(out[:-2] + ".txt", "w") as f:
        for ctx, sid, why, score, pat, ft in report:
            f.write("%-16s 0x%03X %-34s %-12s %.2f %s %s\n" % (
                ctx, sid, "/".join(names.get(sid, ["?"]))[:34], why, score,
                "lf=%.2f H=%.2f lag=%d br=%d" % (ft["lf"], ft["H"], ft["lag"], ft["bright"]) if ft else "-",
                pat.hex()))
    n = sum(1 for r in report if r[4])
    size = sum(len(v) * s for s, v in arrays.values())
    print("sfx rumble: %d contexts, %d patterns (%d ids), %d bytes of tables" % (
        len(cfg["contexts"]), len(set(r[4] for r in report if r[4])), n, size))


if __name__ == "__main__":
    main()
