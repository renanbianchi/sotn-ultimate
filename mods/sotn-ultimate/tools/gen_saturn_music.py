#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Saturn port mod: the Saturn-only music tracks as PS1 XA streams.

Encodes Saturn SD/SDxx.PCM files with bin/satxa (mods/sotn-ultimate/tools/satxa.c) and
appends them to a copy of the retail SD/XA_STR1 (build/us/XA_STR1.unpacked,
which mods/sotn-ultimate/tools/repack_xa.py packs into build/us/XA_STR1., the file
`make disk` takes over the retail one). The retail stream interleaves 8
channels a sector each (music files 0-70, voices 1-99); the new tracks use
file MOD_XA_FILE, one channel each, in one appended region whose unused
slots are the retail filler sector (submode 0).

Writes src/dra/mod_xa_music.h: the XaMusicConfig entries (intro + loop per
track, read by src/dra/sound.c past the retail table) and the MU_MOD_* ids.
The PS1 player times the intro and loop with VSync counts and, when the
loop's runs out, seeks back to the loop entry's sector (CdSoundCommand6).

After the tracks, ONESHOTS: streams with one config each (no loop), from a
PSP .at3 (mods/sotn-ultimate/tools/builder/src/audio.ts encodeSong: the builder's decode +
satxa encstereo, through Node): the PSP's English fairy
song, which src/dra/sound.c ModXaConfig plays for MU_NOCTURNE while the PSP
dub is on.
"""
import json
import math
import os
import subprocess
import sys
import wave

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from psp_dub import audio_cli, ffmpeg  # noqa: E402
from mod_work import work_dir  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../.."))
RETAIL = os.path.join(ROOT, "disks/us/SD/XA_STR1.")
# mods/sotn-ultimate/tools/repack_xa.py packs it into build/us/XA_STR1. (the disc's file)
OUT = os.path.join(ROOT, "build/us/XA_STR1.unpacked")
# the mod configs as written to HEADER, for repack_xa.py (which rewrites them)
OUT_JSON = os.path.join(ROOT, "build/us/mod_xa_music.json")
WORK = work_dir("music")
HEADER = os.path.join(ROOT, "src/dra/mod_xa_music.h")
SATXA = os.path.join(ROOT, "bin/satxa")

RETAIL_CONFIGS = 563  # assets/dra/us/xa_music_config.yaml
MOD_XA_FILE = 100  # unused by the retail stream (files 0-99)
VOLUME = 80
# the player's timers count VSyncs: SOTN's display is 240p NTSC, whose
# refresh is 53693175 / (3413 * 263) = 59.826 Hz, not 59.94 (the interlaced
# rate). At 59.94 the loop timer ran out 0.2% late (0.13 s for SD2C's 64 s
# loop, plus the intro's): the loop start's copy after the loop end played,
# then the seek back and that start again, an audible stutter + gap. (Retail
# uses 60 per second, later still, but its data ends at the loop end.)
# the data repeats each loop body until the track lasts this long (satxa
# enc): the seek back to the loop entry stops the XA stream for the seek's
# time, unavoidable with this player (retail tracks too: their data ends at
# the loop end, nothing duplicated, and their timers run slightly past it),
# so it comes every 4-5 minutes instead of every loop. For every track:
# mods/sotn-ultimate/tools/repack_xa.py drops the region's unused interleave slots, so a
# track costs only its own length (the unpacked region is 8 x the longest)
MIN_SECONDS = 270  # SD2C x4, SD25 x3, the others x2: a seek every ~4.5 min
# and that seek goes to the loop's quietest stretch (satxa enc's fade_ms):
# the loop entry moves there, the data plays on to the same point a pass
# later and fades out over JUMP_FADE_MS, so the pause falls where the music
# is already quiet (Cursed Prison: a silent bar) instead of mid-phrase
JUMP_FADE_MS = 100
# not for the tracks only the Sound Mode player plays (no game music):
# they keep the seek at the loop end
JUMP_SKIP = ("SD24.PCM", "SD28.PCM")


# the loop cache (src/audio/xa_loop.c): these tracks' loop starts play
# from the stage's sound bank (SPU) while the drive seeks back, so the loop is
# gapless as on the Saturn (its 48 KB ADPCM ring buffers ~1.1 s). Their data
# holds one loop body, as retail's; the loop config's entry is CACHE_SECTORS
# sectors (0.64 s) into the loop, where the XA picks up from the cache.
# track -> (stage bank key, Saturn stage it plays in)
CACHE = {"SD25.PCM": "gdn", "SD29.PCM": "rgdn", "SD2C.PCM": "rprs", "SD26.PCM": "prs",
         # the Saturn Richter's Entrance music: its cache in his own NO3 / NP3
         # banks (builder/node/char_banks.ts)
         "SD2A.PCM": "ricent",
         # the Saturn Maria boss fight's (Castle Center): its cache in CEN's
         # bank (builder/src/stage_sounds.ts cenPadded, builder/node/cen_sounds.ts)
         "SD23.PCM": "cen",
         # the Skeleton Leader's fight, in his boss stage's bank ("slb", TE5)
         "SD2B.PCM": "slb"}
# a track made endless (satxa enc's jump): (jump from, jump to, crossfade),
# 44100 Hz samples. The Cursed Prison plays through and fades out on the
# Saturn (135.5 s); its music has no exact repeat (a 35 s phrase, varied each
# pass): it plays to 107.42 s, crossfades over 1 s into 54.54 s and loops the
# 52.88 s between (searched on 4 s of spectra each side, the waveform lined
# up; user-approved by ear 2026-11-26)
JUMP = {"SD26.PCM": (4737222, 2405165, 44100)}
CACHE_SECTORS = 12
# the cache's level: an SPU voice's full volume is half the CD input's full
# scale, and the XA plays at the CD volume 81.9% (DuckStation's SPU view,
# 2026-11-25): hard-panned voices at full volume match it with the samples
# 0.819 / 0.5 louder (the Garden's loop start peaks at 16639: no clipping)
CACHE_BOOST = 0.819 / 0.5
# the cache's span: from CACHE_SKIP input samples into the loop (the music
# has played that far when its voices sound: the XA's copy of the loop start
# runs ~21 ms past the timer, then the key-on takes ~20 ms; measured), to
# CACHE_TAIL samples past the XA's pick-up (it may come a little late)
# (the skip per track: CACHE_BASE plus how late its loop timer fires, its
# whole-VSync rounding up to a frame: cache_skip(); 44 ms was the Garden's)
CACHE_BASE = 0.0327  # s: the key-on's delay
# a track's own extra skip: both hand-overs land on whole VSyncs, so a join
# is up to a frame early or late; where a doubled beat stands out (the Soul
# Prison's dense percussion: a 21 ms repeat measured in mono, 2026-11-26)
# the cache starts later, so the error leans to a few ms dropped instead
# (the Saturn Maria boss, SD23: see CACHE_SEEK)
# (SD23 had 0.0100: 2026-11-29: shift removed (over-tuned), baseline for a
# fresh listen; capture didn't show the remaining blips: possibly emulator /
# SPU. Its CACHE_SEEK 25 -> 26 keeps the read on the same frame, wait 15)
CACHE_LATER = {"SD2C.PCM": 0.015}
# (SD23 2026-11-29: a -8.6 ms try moved the errors around, entry 7.6 ms
# repeated / hand-back 7.1 dropped vs 8.6 / 8.9 dropped without it, the
# same to the ear. GDB: the loop timer exact every loop (3655 frames),
# key-on -> XA on 37 or 38 frames: the drive restarts inside a frame the
# game can't see, so ~one frame of error is this design's floor. Removed.)
# the hand-back: the module reads (Setloc + ReadN, one seek from where the
# drive plays) at the loop config's spare byte's frame after the key-on; the
# XA is back the track's seek time later (CACHE_SEEK: frames from the read to
# its first sector, the seek back's length). It must be back when the cache
# reaches the pick-up point: its audio from cache_skip on, after the key-on's
# delay, plus CACHE_ARRIVE (the XA's own start; the Hell Garden recorded back
# 2.7 frames late at frame 50 against 43.1 from the cache: 4.2)
CACHE_ARRIVE = 4.2
# seek back, frames from the ReadN to the XA back on (GDB, 2026-11-26,
# gdb_join_watch.py: the Hell Garden 26 (read 26, back 52), the Garden 26
# (read 18, back 44); the Soul Prison 26: GDB's 22-23 were off by its ~5
# frame sampling, a recording at 22.5 put the XA back 55 ms late. GDB finds
# the large errors, recordings (1 ms) the last frames)
# the Cursed Prison's 24: its loop the shortest (52.9 s), its seek back too
# (recordings: at 26 the XA back 25 ms early, at 25 10 ms early, a click; at
# 24, a frame later, ~7 ms late: under its cache's short release, ult_74)
# the Saturn Richter's Entrance (SD2A) 28: recordings (2026-11-27, stereo)
# put the XA back 34 ms late at 26, 64 ms late at 24 (~15 ms a frame)
# the Saturn Maria boss's (SD23) 26: mono recordings (2026-11-28) put the XA
# back 11.6 ms early at 26 and 9.3 ms late at 25 (21 ms a frame here); at
# 26 with CACHE_LATER 6 ms: twice the same, the cache start +6.8 ms (a repeat)
# and the hand-back -8.4 ms (the XA ahead): the cache's audio ~7.5 ms behind
# the music -> 13.5 ms; with the cache cut from the XA (CACHE_FROM_XA) and its
# short release (builder/src/cen_sounds.ts CEN_CACHE), the hand-back's level
# rise was the fade summed with the XA (recordings, 2026-11-28). At 13.5 ms the
# start measured -0.6 ms, the hand-back -17.6: the later cache moved the read a
# whole frame earlier (spare byte 15 -> 14): 25 puts it back. Then the
# start measured ~0 or ~-13 ms, by loop (the key-on lands on one frame or
# the next; the XA's restart inside a frame can't be known): 10 ms, the two
# cases either side of zero (2026-11-29)
CACHE_SEEK = {"SD29.PCM": 26, "SD25.PCM": 26, "SD2C.PCM": 26, "SD26.PCM": 24,
              # SD23: 26, no shift (wait 15; 2026-11-29, see CACHE_LATER)
              "SD2A.PCM": 28, "SD23.PCM": 26,
              # SD2B: 29.7 ms of time inserted at the hand-back at 26, 62.7 at
              # 24 (recordings 2026-11-29, the start join seamless both): the
              # XA arrives LATE, so a higher seek = an earlier XA (~16.5 ms a
              # frame); 28 is SD2A's, the same audio
              "SD2B.PCM": 28}
# XA sectors more cache for a track whose seek back outlasts CACHE_SECTORS:
# the Hell Garden's (its loop, 136 s, the longest) came back 33-36 ms late
# whatever the read's lead (recorded 2026-11-26, mono and stereo). The module
# adds them to the pick-up point (the intro config's spare byte, x 8)
CACHE_EXTRA = {"SD29.PCM": 2}


def cache_sectors(pcm):
    return CACHE_SECTORS + CACHE_EXTRA.get(pcm, 0)


def extra_frames(pcm):
    """how much shorter the loop timer is for the extra sectors (VSyncs):
    the key-on comes that much earlier, the seek back starts that much
    sooner (the module's own shift stays MOD_XA_CACHE_FRAMES)"""
    return round(CACHE_EXTRA.get(pcm, 0) * 2016 / 37800 * VSYNC_HZ)
CACHE_TAIL = 2205  # 50 ms
# the cache's audio for builder/node/stage_sounds.ts: 44100 Hz stereo, the
# track's gain applied (that tool resamples and encodes it into the bank)
CACHE_WAV = os.path.join(ROOT, "build/us/mod_xa_cache_%s.wav")
# where each cache starts and how long it is, for the release builder (its
# src/xa_cache.ts cuts the same WAVs from the player's discs;
# node/make_hollow.ts puts this in the manifest): cache_skip needs the
# track's timers, and the loop configs with cache_wait are compiled into DRA
CACHE_JSON = os.path.join(ROOT, "build/us/mod_xa_cache.json")


# a cached track's loop entry, sectors into the loop body (satxa enc's
# negative fade_ms: no fade, the data plays on seamlessly): the cache's two
# joins (its start, the hand-back 12 sectors on) land on that moment of the
# loop instead of its start. The Saturn Maria boss (SD23): its loop start's
# hand-back fell on dense music; 48 (2.56 s in) is a quiet moment, a
# one-frame slip there scoring ~9x less (measured,
# simulated slips user-picked 2026-11-30; the music is the same loop)
LOOP_ENTRY = {"SD23.PCM": 48}


def jump_fade_ms(pcm):
    if pcm in LOOP_ENTRY:
        return -LOOP_ENTRY[pcm]
    return 0 if pcm in JUMP_SKIP or pcm in CACHE else JUMP_FADE_MS


# one loop body, no repeats: the Skeleton Leader's boss music (~6 MB less
# disc). It has a loop cache now, in his boss stage's bank (TE5, the "slb"
# bank, stage_sounds.ts; xa_loop.c g_XaCachedStages has MOD_STAGE_SLB: like
# the Garden's, its reverb depth is the global one, set only by sequences)
# (2026-11-29; CACHE_SEEK a first value until recorded)
ONE_BODY = ("SD2B.PCM",)


def min_seconds(pcm):
    return 0 if pcm in CACHE or pcm in ONE_BODY else MIN_SECONDS


def CACHE_FRAMES():
    """the cache's length in VSyncs (MOD_XA_CACHE_FRAMES)"""
    return round(CACHE_SECTORS * 2016 / 37800 * VSYNC_HZ)


def cache_skip(info, pcm=None):
    """input samples into the loop where the cache starts (see CACHE_BASE)"""
    # the loop timer ModXaLoop sets (the plain one less MOD_XA_CACHE_FRAMES)
    # against the exact time from the hand-over to the loop end
    full = int(info["repeats"]) * float(info["loop_seconds"]) * VSYNC_HZ
    x = full - cache_sectors(pcm) * 2016 / 37800 * VSYNC_HZ
    late = (round(full) - extra_frames(pcm) - CACHE_FRAMES() + 1 - x) / VSYNC_HZ
    return round((CACHE_BASE + late + CACHE_LATER.get(pcm, 0)) * 44100)


def cache_wait(info, pcm):
    """the loop config's spare byte: frames from the cache's key-on to the
    read (xa_loop.c, ModXaLoop step 2)"""
    back = (cache_sectors(pcm) * 2016 / 37800 - cache_skip(info, pcm) / 44100 +
            CACHE_BASE) * VSYNC_HZ + CACHE_ARRIVE
    return round(back - CACHE_SEEK[pcm])


# caches cut from the track's own XA, decoded, instead of the Saturn's audio:
# its sound as the XA's (4-bit noise and all) where the change of sound at
# the hand-back was heard (the Cursed Prison's quiet music; recorded
# 2026-11-26: the XA +6 dB at 11-14 kHz against the cache)
# the Saturn Maria boss (SD23): a bump heard at both ends with the hand-back
# measured 2 ms off (recordings, 2026-11-28): its dense music, clean against
# the XA around it
CACHE_FROM_XA = {"SD26.PCM", "SD23.PCM"}


def write_cache_xa(pcm, skip, info):
    """write_cache from the XA: 37800 Hz, the track's gain already in it"""
    import struct
    dec = os.path.join(WORK, pcm + ".dec.wav")
    subprocess.run([SATXA, "dec", info["xa"], dec, info["file"], info["ch"]],
                   check=True, capture_output=True)
    k = 37800 / 44100
    with wave.open(dec) as w:
        assert w.getframerate() == 37800 and w.getnchannels() == 2
        # (the loop start: the entry sector, satxa enc's loop on a boundary)
        w.setpos(int(info["intro_sectors"]) * 2016 + round(skip * k))
        raw = w.readframes(cache_sectors(pcm) * 2016 - round(skip * k) + round(CACHE_TAIL * k))
    v = struct.unpack("<%dh" % (len(raw) // 2), raw)
    assert max(abs(x) for x in v) * CACHE_BOOST < 32767, pcm + ": the boosted cache clips"
    out = struct.pack("<%dh" % len(v), *(max(-32768, min(32767, round(x * CACHE_BOOST))) for x in v))
    with wave.open(CACHE_WAV % CACHE[pcm], "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(37800)
        w.writeframes(out)


def write_cache(pcm, gain, skip):
    """The Saturn loop's first CACHE_SECTORS XA sectors (x 2352 input
    samples each: satxa enc puts the loop start on a sector boundary)."""
    import struct
    src = os.path.join(ROOT, "disks/saturn/SD", pcm)
    with open(src, "rb") as f:
        loop = struct.unpack(">I", f.read(16)[12:16])[0]
    if pcm in JUMP:  # (the loop start after the jump's crossfade)
        loop = JUMP[pcm][1] + JUMP[pcm][2] // 2
    full = os.path.join(WORK, pcm + ".wav")
    subprocess.run([SATXA, "wav", src, full], check=True, capture_output=True)
    with wave.open(full) as w:
        assert w.getframerate() == 44100 and w.getnchannels() == 2
        w.setpos(loop + skip)
        raw = w.readframes(cache_sectors(pcm) * 2352 - skip + CACHE_TAIL)
    v = struct.unpack("<%dh" % (len(raw) // 2), raw)
    g = gain * CACHE_BOOST
    assert max(abs(x) for x in v) * g < 32767, pcm + ": the boosted cache clips"
    out = struct.pack("<%dh" % len(v), *(max(-32768, min(32767, round(x * g))) for x in v))
    with wave.open(CACHE_WAV % CACHE[pcm], "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(44100)
        w.writeframes(out)
VSYNC_HZ = 53693175 / (3413 * 263)

# (MU_ name, Saturn file, gain): gains bring the Saturn mixes (RMS 9195,
# 4987...; `bin/satxa wav` decodes one to measure it) to the retail tracks'
# level (RMS ~2400-3500 at volume 64-84): ~3200
TRACKS = [
    ("MU_MOD_SKELETON_LEADER", "SD2B.PCM", 0.35),  # Saturn 0x12B, boss
    ("MU_MOD_UNDERGROUND_GARDEN", "SD25.PCM", 0.64),  # Saturn 0x125
    ("MU_MOD_CURSED_PRISON", "SD26.PCM", 0.73),  # Saturn 0x126 (RMS 4344)
    # the inverted castle's (Saturn stage table rows 0x62 / 0x63)
    ("MU_MOD_HELL_GARDEN", "SD29.PCM", 0.57),  # Saturn 0x129 (RMS 5630)
    ("MU_MOD_SOUL_PRISON", "SD2C.PCM", 0.33),  # Saturn 0x12C (RMS 9803)
    # the Entrance in Richter mode (Saturn game.c func_060727DC; Maria's
    # is 0x12C, the Soul Prison's track)
    ("MU_MOD_RICHTER_ENTRANCE", "SD2A.PCM", 0.40),  # Saturn 0x12A (RMS 7931)
    # the Maria boss fight in the Castle Center (Saturn STAGE_14 boss step 2
    # plays 0xE0000123; no PS1 track matches it: chroma check against every
    # US XA track, best 0.88 where the same pieces score ~1.0)
    ("MU_MOD_MARIA_BOSS", "SD23.PCM", 0.49),  # Saturn 0x123 (RMS 6491)
    # only in the Saturn's sound mode (TITLE.PRG playlist 0x060B2CF4,
    # src/st/sel/2C048.c ModSound*): the Master Librarian's theme (on PS1 a
    # sequence, MU_SEQ_LIBRARIAN, LIB only), the Cursed Prison theme's long
    # version (SD26 + more, chroma 0.995) and SD28, used nowhere else
    ("MU_MOD_OLD_LIBRARIAN", "SD24.PCM", 0.40),  # Saturn 0x124 (RMS 8062)
    ("MU_MOD_SOUND_2D", "SD2D.PCM", 0.70),  # Saturn 0x12D (RMS 4597)
    ("MU_MOD_SOUND_28", "SD28.PCM", 0.49),  # Saturn 0x128 (RMS 6584)
    # the prologue scroll's Moonlight Nocturne with the Saturn's Japanese
    # narration (JP dub; src/st/st0/prologue_scroll.c): no loop, 104.8 s (the
    # PSP's res/ps/sound PS_OP_NA.at3 is the same recording, correlation
    # 0.93). RMS 2918; 1.10 (16 clipped samples of 9.2 M) brings it near the
    # retail config 0x40's 3456, played at its volume (TRACK_VOLUME)
    ("MU_MOD_PROLOGUE_JP", "SD21.PCM", 1.10),  # Saturn 0x121
]
# a track's config volume other than VOLUME (retail's for the one it replaces)
TRACK_VOLUME = {"MU_MOD_PROLOGUE_JP": 122}
# (MU_ name, PSP .at3, gain, retail config it stands in for, that config's
# volume): one config each, mode 2 (a one-shot, timer + 20) as retail's.
# PS_HEKIRU.at3 ("Hekiru" = Hekiru Shiina, the singer) is the fairy's
# Nocturne: res/ps/snd_e/PS_BGM the English recording (2007), res/ps/sound
# the Japanese one (the PS1's). Same arrangement as the PS1 XA (config 0x3F,
# 139 s timer); the gain brings its active RMS (8711) to the PS1 one's (3856)
PSP_BGM = os.path.join(ROOT, "disks/psp/snd_e/PS_BGM")
ONESHOTS = [
    ("MU_MOD_NOCTURNE_EN", "PS_HEKIRU.at3", 0.44, 0x3F, 64),
    # the prologue scroll's Moonlight Nocturne with the PSP's English
    # narration (PSP dub; src/st/st0/prologue_scroll.c), as retail config 0x40
    # (105.4 s, RMS 3456, volume 122): RMS 5697, 0.56 = the JP one's level
    ("MU_MOD_PROLOGUE_EN", "PS_OP_NA.at3", 0.56, 0x40, 122),
    # the PSP's ending theme, "Mournful Serenade" (Michiru Yamane, 277.8 s;
    # the English and Japanese folders have the same file): the staff roll's
    # first song with the PSP English dub, its second with the others
    # (src/credits/credits.c), as retail config 0x3C ("I Am the Wind",
    # volume 72): active RMS 6334, 0.62 = about the one-shots' 3900
    ("MU_MOD_CREDITS_PSP", "PS_CREDIT.at3", 0.62, 0x3C, 72),
]
# a one-shot's timer ends this many VSyncs after its last sound
ONESHOT_MARGIN = 3
ONESHOT_SILENCE = 300  # a sample under this (both channels) is silence
# 8 channels (a sector each) per appended region: stream k (the tracks, then
# the one-shots) is file MOD_XA_FILE + k // 8, channel k % 8 (repack_xa.py
# repacks them anyway)
assert len(TRACKS) + len(ONESHOTS) <= 16
SECTOR = 2352


def build():
    os.makedirs(WORK, exist_ok=True)
    # only when satxa.c changed: a fresh binary is newer than every encode
    # cached against it (psp_dub.py), which re-encoded all the dub lines
    src = os.path.join(ROOT, "mods/sotn-ultimate/tools/satxa.c")
    if not os.path.exists(SATXA) or os.path.getmtime(SATXA) < os.path.getmtime(src):
        subprocess.run(["gcc", "-O2", "-Wall", "-o", SATXA, src, "-lm"], check=True)
    infos = []
    for k, (name, pcm, gain) in enumerate(TRACKS):
        xa = os.path.join(WORK, pcm + ".xa")
        out = subprocess.run([SATXA, "enc", os.path.join(ROOT, "disks/saturn/SD", pcm),
                              xa, str(MOD_XA_FILE + k // 8), str(k % 8), str(gain),
                              str(min_seconds(pcm)), str(jump_fade_ms(pcm))] +
                             [str(v) for v in JUMP.get(pcm, ())],
                             check=True, capture_output=True, text=True).stdout.split()
        info = dict(zip(out[0::2], out[1::2]))
        info["xa"] = xa
        info["file"], info["ch"] = str(MOD_XA_FILE + k // 8), str(k % 8)
        infos.append(info)
        if pcm in CACHE_FROM_XA:
            write_cache_xa(pcm, cache_skip(info, pcm), info)
        elif pcm in CACHE:
            write_cache(pcm, gain, cache_skip(info, pcm))
            print("%s: loop cache from %d samples into the loop" % (pcm, cache_skip(info, pcm)))
    with open(CACHE_JSON, "w") as f:
        json.dump({"tracks": [{"pcm": pcm, "key": CACHE[pcm], "trackId": RETAIL_CONFIGS + k * 2,
                               "skip": cache_skip(infos[k], pcm), "sectors": cache_sectors(pcm),
                               "fromXa": pcm in CACHE_FROM_XA, "introSectors": int(infos[k]["intro_sectors"]),
                               "wait": cache_wait(infos[k], pcm)}
                              for k, (name, pcm, gain) in enumerate(TRACKS) if pcm in CACHE],
                   "tail": CACHE_TAIL, "boost": CACHE_BOOST}, f)
    exe, path_of = ffmpeg()
    for j, (name, at3, gain, like, vol) in enumerate(ONESHOTS):
        k = len(TRACKS) + j
        xa = os.path.join(WORK, at3 + ".xa")
        # the gain in the float decode: a 16-bit decode first clipped the
        # peaks over full scale (as psp_dub.py HEADROOM); the end: the last
        # sample (either channel) over ONESHOT_SILENCE
        r = audio_cli("song", os.path.join(PSP_BGM, at3), xa, repr(gain), ONESHOT_SILENCE,
                      MOD_XA_FILE + k // 8, k % 8)
        info = {"sectors": str(r["sectors"]), "xa": xa, "seconds": r["last_sample"] / 37800}
        infos.append(info)

    retail_size = os.path.getsize(RETAIL)
    assert retail_size % (SECTOR * 8) == 0
    region = retail_size // SECTOR  # first sector of the region, in the file
    with open(RETAIL, "rb") as f:
        f.seek(0)
        # a retail filler sector: submode 0 (no audio)
        filler = None
        for i in range(64):
            s = f.read(SECTOR)
            if s[18] == 0:
                filler = s
                break
    if filler is None:
        with open(RETAIL, "rb") as f:
            for i in range(retail_size // SECTOR):
                s = f.read(SECTOR)
                if s[16:20] == b"\0\0\0\0":
                    filler = s
                    break
    assert filler is not None
    streams = [open(i["xa"], "rb").read() for i in infos]
    # one region per 8 tracks, one after the other: rows of 8 sectors
    groups = [list(range(g, min(g + 8, len(infos)))) for g in range(0, len(infos), 8)]
    regions = []  # first sector of each region, in the file
    start = region
    tmp = OUT + ".tmp"
    with open(RETAIL, "rb") as src, open(tmp, "wb") as dst:
        while True:
            b = src.read(1 << 24)
            if not b:
                break
            dst.write(b)
        for g in groups:
            regions.append(start)
            count = max(len(streams[k]) // SECTOR for k in g)
            for r in range(count):
                for ch in range(8):
                    k = g[0] + ch
                    if k in g and r * SECTOR < len(streams[k]):
                        dst.write(streams[k][r * SECTOR:(r + 1) * SECTOR])
                    else:
                        dst.write(filler)
            start += count * 8
    os.replace(tmp, OUT)

    def entries(k, info):
        reg = regions[k // 8]
        intro = round(float(info["intro_seconds"]) * VSYNC_HZ)
        reps = int(info["repeats"])
        loop = round(reps * float(info["loop_seconds"]) * VSYNC_HZ)
        loop_addr = reg + int(info["intro_sectors"]) * 8
        # (a cached track's configs too: the resident module's ModXaLoop
        # shifts its loop entry and timer when the cache plays, xa_loop.c)
        f, ch = MOD_XA_FILE + k // 8, k % 8
        vol = TRACK_VOLUME.get(TRACKS[k][0], VOLUME)
        # a cached track's loop config: its spare byte (unk22f) the frames
        # from the cache's key-on to the read (xa_loop.c, ModXaLoop step 4)
        wait = extra = 0
        if k < len(TRACKS) and TRACKS[k][1] in CACHE:
            n = cache_sectors(TRACKS[k][1])
            wait = cache_wait(info, TRACKS[k][1])
            extra = (n - CACHE_SECTORS) * 8
            loop -= extra_frames(TRACKS[k][1])
            # (the first pass: the intro's timer switches to that shorter
            # one at the loop entry, sound.c; it ends where the others do)
            intro += extra_frames(TRACKS[k][1])
        return ([reg, intro, f, ch, vol, extra, 1],
                [loop_addr, loop, f, ch, vol, wait, 0])

    def oneshot(j):
        k = len(TRACKS) + j
        timer = math.ceil(infos[k]["seconds"] * VSYNC_HZ) + ONESHOT_MARGIN
        return [regions[k // 8], timer, MOD_XA_FILE + k // 8, k % 8, ONESHOTS[j][4], 0, 2]

    configs = []
    for k, info in enumerate(infos[:len(TRACKS)]):
        configs.extend(entries(k, info))
    for j in range(len(ONESHOTS)):
        configs.append(oneshot(j))
    with open(OUT_JSON, "w") as f:
        json.dump(configs, f)
    with open(HEADER, "w") as f:
        f.write("// Generated by mods/sotn-ultimate/tools/gen_saturn_music.py, do not edit\n")
        f.write("// Saturn-only music, appended to SD/XA_STR1 (files %d+)\n" % MOD_XA_FILE)
        f.write("#define MOD_XA_RETAIL_CONFIGS %d\n" % RETAIL_CONFIGS)
        for k, ((name, pcm, gain), info) in enumerate(zip(TRACKS, infos)):
            f.write("#define %s 0x%X // %s\n" % (name, 0x300 + RETAIL_CONFIGS + k * 2, pcm))
        for j, (name, at3, gain, like, vol) in enumerate(ONESHOTS):
            f.write("#define %s 0x%X // PSP %s\n" % (
                name, 0x300 + RETAIL_CONFIGS + len(TRACKS) * 2 + j, at3))
        f.write("#define MOD_XA_CONFIGS %d\n" % (len(TRACKS) * 2 + len(ONESHOTS)))
        # the loop cache: its length (XA sectors) and the cached tracks'
        # first config (the id CdSoundCommand6 is queued with)
        f.write("#define MOD_XA_CACHE_SECTORS %d\n" % CACHE_SECTORS)
        # its length in VSyncs (the module waits that long, less a lead)
        f.write("#define MOD_XA_CACHE_FRAMES %d\n" % round(
            CACHE_SECTORS * 2016 / 37800 * VSYNC_HZ))
        for k, (name, pcm, gain) in enumerate(TRACKS):
            if pcm in CACHE:
                f.write("#define MOD_XA_CACHE_%s %d // %s\n" % (
                    CACHE[pcm].upper(), RETAIL_CONFIGS + k * 2, name))
        f.write("#ifdef MOD_XA_MUSIC_TABLE\n")
        f.write("static const XaMusicConfig g_ModXaMusicConfigs[] = {\n")
        for k, ((name, pcm, gain), info) in enumerate(zip(TRACKS, infos)):
            f.write("    // %s: to the loop entry %.2f s (%d sectors into the loop), loop %.2f s x %d\n" % (
                pcm, float(info["intro_seconds"]), int(info["quiet_sectors"]),
                float(info["loop_seconds"]), int(info["repeats"])))
            for e in entries(k, info):
                f.write("    {%d, %d, %d, %d, %d, %d, %d},\n" % tuple(e))
        for j, (name, at3, gain, like, vol) in enumerate(ONESHOTS):
            f.write("    // PSP %s: %.2f s, one-shot (as config 0x%X)\n" % (
                at3, infos[len(TRACKS) + j]["seconds"], 0x300 + like))
            f.write("    {%d, %d, %d, %d, %d, %d, %d},\n" % tuple(configs[len(TRACKS) * 2 + j]))
        f.write("};\n#endif\n")
    count = start - region
    print("saturn music: %d tracks + %d one-shots, %d sectors appended to XA_STR1" % (
        len(TRACKS), len(ONESHOTS), count))


if __name__ == "__main__":
    build()
