#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Guards the Saturn music's seamless loops (src/audio/xa_loop.c) and the
fixes around them, so a later change can't switch them off unnoticed
(2026-12-19). Run by build_disc.sh after the disc is made; prints one OK /
FAIL line per part and exits 1 on any FAIL.

1. The banks on the disc. A cached song joins its loop only when the stage's
   sound bank (vab 3) carries that song's cache: "XAC1" at VH +0x1C and the
   track id at VH +0x10 (xa_loop.c ModXaLoop). Checked for
   - every stage whose music (DRA's g_StagesLba) is a cached song, both dubs'
     banks (PS1: vhOff; PSP: OFF_BIN_SFX_PSP - 1 + name);
   - the Entrance (NO3 / NP3) for every player, the bank the resident's
     g_ModCharBanks gives them (first row whose players include them, as
     char_banks.h ModCharBanksApply) against the song DRA's ModStageMusic
     picks for them (mirrored below; the source is checked to still say so).
2. The wiring, in the built code and the source: the things the loops were
   lost to before.
   - DRA calls the loop hook (sound.c MOD_RES_XA_LOOP) and the resident
     header still points xaLoop at ModXaLoop.
   - The resident's ModResFrame calls ModCharBanksApply (the banks every
     frame: SEL's last frame left Saturn Richter on the ride bank, report
     2026-12-19), which runs ModCharSwapMusic (inlined: the Entrance's song
     and bank after a costume swap, flagged by the pause menu).
   - The pause menu's swap calls ModCharBanksApply, and its file load puts
     DRA's caption sheet back (LoadGfxAsync(ANIMSET_DRA(1)): "Level up" was
     blank after a swap).
   - The info bar's strings (MOD_SCREEN_HINT) use no ASCII digit, ':' or
     ',' (its font draws a star for '1').
Usage: check_music_loops.py [build/sotn.us.bin]"""
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
MOD = os.path.join(ROOT, "mods/sotn-ultimate")
IMG = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build/sotn.us.bin")
RES_ELF = os.path.join(ROOT, "build/us/mod/resident/resident.elf")
DRA = open(os.path.join(ROOT, "build/us/DRA.BIN"), "rb").read()
DRA_BASE = 0x800A0000
STAGES_LBA = 0x800A3AD8  # DRA's g_StagesLba (stride 0x2C)
STAGE_NP3, STAGE_NO3 = 0x07, 0x41
WHO = {"Alucard": 1, "Richter PS1": 2, "Richter Saturn": 4,
       "Maria PSP": 8, "Maria Saturn": 16}
bad = []


def src(path):
    """a source file without its comments"""
    s = open(os.path.join(ROOT, path)).read()
    s = re.sub(r"/\*.*?\*/", "", s, flags=re.S)
    return re.sub(r"//[^\n]*", "", s)


def define(path, name):
    m = re.search(r"#define %s\s+(0x[0-9A-Fa-f]+|\d+)" % name,
                  open(os.path.join(ROOT, path)).read())
    if not m:
        bad.append("%s not in %s" % (name, path))
        return 0
    return int(m.group(1), 0)


XA_H = "src/dra/mod_xa_music.h"
FIRST_CACHED = define(XA_H, "MOD_XA_RETAIL_CONFIGS")
CACHES = {int(v): n for n, v in re.findall(
    r"#define MOD_XA_CACHE_(\w+) (\d+)", open(os.path.join(ROOT, XA_H)).read())
    if n not in ("SECTORS", "FRAMES")}
MU_RIC_ENT = define(XA_H, "MU_MOD_RICHTER_ENTRANCE")
MU_SOUL = define(XA_H, "MU_MOD_SOUL_PRISON")
SFX_PSP = define("include/lba_us.h", "OFF_BIN_SFX_PSP")
img = open(IMG, "rb")


def vh_track(sector):
    """the bank's cache track id, or None without the XAC1 mark"""
    img.seek(sector * 2352 + 24)
    vh = img.read(0x20)
    return struct.unpack_from("<H", vh, 0x10)[0] if vh[0x1C:0x20] == b"XAC1" else None


def check_bank(what, sector, track):
    got = vh_track(sector)
    if got != track:
        bad.append("%s: bank at sector 0x%X has cache %s, its song needs %d (%s)"
                   % (what, sector, got, track, CACHES.get(track, "?")))


def stage_lba(stage):
    o = STAGES_LBA - DRA_BASE + stage * 0x2C
    vh, music, name = (struct.unpack_from("<I", DRA, o + k)[0] for k in (0x0C, 0x18, 0x24))
    return vh, music, name


# 1a. every stage whose own music is a cached song
n_stage = 0
for stage in range(0x60):
    vh, music, name = stage_lba(stage)
    track = music - 0x300
    if FIRST_CACHED <= track and track in CACHES and vh:
        n_stage += 1
        check_bank("stage 0x%02X PS1 dub" % stage, vh, track)
        if SFX_PSP and name:
            check_bank("stage 0x%02X PSP dub" % stage, SFX_PSP - 1 + name, track)

# 1b. the Entrance per player, from the resident's table
def section(elf, name):
    out = subprocess.run(["mipsel-linux-gnu-objdump", "-h", elf],
                         capture_output=True, text=True).stdout
    for l in out.splitlines():
        p = l.split()
        if len(p) > 5 and p[1] == name:
            return int(p[3], 16), int(p[5], 16), int(p[2], 16)  # vma, file off, size
    return None


nm = subprocess.run(["mipsel-linux-gnu-nm", RES_ELF], capture_output=True, text=True).stdout
rsym = {p[2]: int(p[0], 16) for p in (l.split() for l in nm.splitlines()) if len(p) == 3}
elf = open(RES_ELF, "rb").read()
rows = []
if "g_ModCharBanks" not in rsym:
    bad.append("g_ModCharBanks not in resident.elf")
else:
    a = rsym["g_ModCharBanks"]
    for sec in (".hi", ".rodata", ".data"):
        s = section(RES_ELF, sec)
        if s and s[0] <= a < s[0] + s[2]:
            o = s[1] + a - s[0]
            while elf[o]:
                rows.append((elf[o], elf[o + 1]) + struct.unpack_from("<Ii", elf, o + 4))
                o += 12
            break
    if not rows:
        bad.append("g_ModCharBanks: no rows read")


def music_for(stage, who):
    """DRA's ModStageMusic (src/dra/5087C.c) for a player in this stage"""
    if stage in (STAGE_NO3, STAGE_NP3):
        if who == WHO["Richter Saturn"]:
            return MU_RIC_ENT
        if who == WHO["Maria Saturn"]:
            return MU_SOUL
    return stage_lba(stage)[1]


n_who = 0
for stage, sname in ((STAGE_NO3, "NO3"), (STAGE_NP3, "NP3")):
    for wname, bit in WHO.items():
        r = next((r for r in rows if r[0] == stage and r[1] & bit), None)
        track = music_for(stage, bit) - 0x300
        if track not in CACHES:
            continue
        n_who += 1
        if r is None:
            bad.append("%s %s: no bank row (cached song %d)" % (sname, wname, track))
            continue
        check_bank("%s %s PS1 dub" % (sname, wname), r[2], track)
        if SFX_PSP and r[3]:
            check_bank("%s %s PSP dub" % (sname, wname), SFX_PSP - 1 + r[3], track)

# the mirror above must still be what DRA does
s = src("src/dra/5087C.c")
m = re.search(r"u32 ModStageMusic\(void\) \{(.*?)\n\}", s, re.S)
if not m or "MOD_RIC_COSTUME2()" not in m.group(1) or \
        "return MU_MOD_RICHTER_ENTRANCE" not in m.group(1) or \
        "return MU_MOD_SOUL_PRISON" not in m.group(1):
    bad.append("5087C.c ModStageMusic changed: update music_for() here")

# 2. the wiring
if "MOD_RES_XA_LOOP()" not in src("src/dra/sound.c"):
    bad.append("sound.c no longer calls MOD_RES_XA_LOOP (the loop hook)")
if not re.search(r"\.word ModXaLoop", open(os.path.join(MOD, "src/resident/resident.c")).read()):
    bad.append("resident header lost ModXaLoop")


def calls(elf_path, func, callee):
    """a jal to callee inside func (its nm -S range: objdump's local LM
    labels split the listing)"""
    nm = subprocess.run(["mipsel-linux-gnu-nm", "-S", elf_path],
                        capture_output=True, text=True).stdout
    rng = [(int(p[0], 16), int(p[1], 16)) for p in (l.split() for l in nm.splitlines())
           if len(p) == 4 and p[3] == func]
    if not rng:
        return False
    a, n = rng[0]
    out = subprocess.run(["mipsel-linux-gnu-objdump", "-d", "--no-show-raw-insn",
                          "--start-address=0x%X" % a, "--stop-address=0x%X" % (a + n),
                          elf_path], capture_output=True, text=True).stdout
    return re.search(r"\bjal\s+[0-9a-f]+ <%s>" % re.escape(callee), out) is not None


if not calls(RES_ELF, "ModResFrame", "ModCharBanksApply"):
    bad.append("resident ModResFrame no longer calls ModCharBanksApply")
# (ModCharSwapMusic is inlined into it: its calls show there)
for callee in ("ModStageMusic", "func_80131F68", "SsUtAllKeyOff"):
    if not calls(RES_ELF, "ModCharBanksApply", callee):
        bad.append("ModCharBanksApply lost the swap's music step (no %s call)" % callee)
# the swap's bank load: on the stage's row (the menu's exit leaves
# g_LoadOvlIdx at the familiar's: hung), after the CD is free
cb = src("mods/sotn-ultimate/src/characters/shared/char_banks.c")
if "g_LoadOvlIdx = g_StageId;" not in cb or "g_IsUsingCd" not in cb:
    bad.append("char_banks.c's swap load lost g_LoadOvlIdx = g_StageId or its g_IsUsingCd wait")
cm = src("mods/sotn-ultimate/src/pause_menu/charmenu.c")
if "ModCharBanksApply();" not in cm:
    bad.append("charmenu.c's swap no longer calls ModCharBanksApply")
if not re.search(r"g_ModDub\.swapMusic\s*=[^;]*ModStageMusic\(\)", cm):
    bad.append("charmenu.c's swap no longer sets g_ModDub.swapMusic")
sw = src("mods/sotn-ultimate/src/pause_menu/menu_mod_charmenu.h")
m = re.search(r"static s32 ModCharSwapLoad\(void\) \{(.*?)\n\}", sw, re.S)
if not m or "LoadGfxAsync(ANIMSET_DRA(1));" not in m.group(1):
    bad.append("ModCharSwapLoad no longer reloads DRA's caption sheet (ANIMSET_DRA(1))")
m = re.search(r'#define MOD_SCREEN_HINT "([^"]*)"',
              open(os.path.join(MOD, "include/mod/resident.h")).read())
txt = re.sub(r"\\[0-7]{3}", "", m.group(1)) if m else "1"
if re.search(r"[0-9:,]", txt):
    bad.append("MOD_SCREEN_HINT has an ASCII digit / ':' / ',' (the info bar's "
               "font: full-width ones, \\202\\117.. for 0..)")

for b in bad:
    print("FAIL music loops:", b)
if bad:
    sys.exit(1)
print("OK music loops: %d stage banks, %d Entrance player banks, wiring" % (n_stage, n_who))
