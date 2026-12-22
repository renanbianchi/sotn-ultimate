# Music loop cache and character sound banks

How the mod makes Saturn music loop without the PS1's seek gap, and how a
stage can load a different sound bank per character. Read this before
changing any of: `tools/gen_saturn_music.py`, `tools/satxa.c`,
`tools/builder/src/stage_sounds.ts`, `tools/builder/node/entrance_cache.ts`,
`tools/builder/src/char_banks.ts`, `tools/builder/node/char_banks.ts`,
`tools/builder/node/cen_sounds.ts`, `tools/builder/src/xa_cache.ts`,
`tools/builder/src/no3_sounds.ts`, `src/audio/xa_loop.c`,
`src/characters/shared/char_banks.h`, `src/dra/cd.c`'s stage sound block.

## 1. The loop cache

### Why

The PS1 player loops an XA track by seeking back to its loop entry
(`src/dra/sound.c` `CdSoundCommand6`); the stream stops for the seek, about
half a second. The Saturn's player keeps ~1.1 s of the music in RAM while its
drive seeks, so its loops are gapless. The cache does the same with the SPU:
the first 0.64 s of the loop (12 XA sectors) sits in the stage's sound bank;
at the loop the SPU plays it while the drive seeks, and the XA takes over
where the cache's audio ends.

### The pieces

| Piece | What it does |
|---|---|
| `tools/gen_saturn_music.py` `CACHE` | the cached tracks (Saturn `.PCM` -> cache key). For each: one loop body only (no repeats), the cache WAV `build/us/mod_xa_cache_<key>.wav`, the loop config's spare byte (`unk22f`) = the frame of the hand-back read, `#define MOD_XA_CACHE_<KEY>` = the track's first config id |
| `CACHE_SEEK` | frames from the read to the XA back on, per track (measured, see Calibration) |
| `CACHE_EXTRA` | XA sectors more cache for a track whose seek is too long (Hell Garden: 2) |
| `CACHE_FROM_XA` | cut the cache from the track's own decoded XA (its 4-bit noise and all) instead of the Saturn's audio: where the change of sound at the hand-back was heard (Cursed Prison) |
| `JUMP` | a track with no loop of its own made endless: play to A, crossfade into B, loop from there (`satxa enc` jump args; Cursed Prison 107.42 s -> 54.54 s, 1 s) |
| `build/us/mod_xa_cache.json` | written by `gen_saturn_music.py` for the release builder: per cached track its key, first config id, `cache_skip`, sectors, `CACHE_FROM_XA`, the loop entry's sector (and `cache_wait`, for the test); `CACHE_TAIL`, `CACHE_BOOST`. `make_hollow.ts` puts it in the manifest (`music.cache`) |
| `builder/src/xa_cache.ts` | the release builder's `write_cache` / `write_cache_xa`: each cache WAV from the player's Saturn disc (`satxa wav`) or from the builder's own encode of the track (`satxa dec`), made once per build for every converter that needs one (`node/test_xa_cache.ts`: identical to the build's WAVs) |
| `builder/src/stage_sounds.ts` `addCache` | puts the cache in a bank: two tones (left, right) in the bank's LAST program (8 in the Saturn stage banks, 9 where a retail bank's programs are all taken), at the highest rate of `CACHE_RATES` that ends before `CACHE_TOP`; pre-emphasised against the SPU's Gaussian interpolation; header marker `"XAC1"` at VH +0x1C and the track's first config id at VH +0x10 (reserved0) |
| `builder/src/stage_sounds.ts` `cenPadded` | the Castle Center's banks (VH 4 sectors + VB, padded to the retail size by one blank sample: `cen_sounds.ts` `finishCen`, `gen_cenp_sounds.py`): the blank back to 48 bytes, the Saturn fight's cache (if given) in a new program 8, the blank grown again so every CEN bank's VB ends exactly at `CACHE_TOP` (`CEN_SECTORS` = 67 sectors laid out). See CEN's banks below |
| `cacheAdsr2` (per bank) | the tones' release (default `0x5FEA`, ~40 ms; Cursed Prison `0x5FE8`, ~10 ms: in step with the XA the longer one bumped the level) |
| `src/audio/xa_loop.c` | `ModXaReverb` (every frame, from the pad hook): the reverb type OFF in the cached stages (`g_XaCachedStages`) or while a marked bank is loaded, back on (cleared) once another bank is in and the CD is idle. `ModXaLoop` (DRA's `CdSoundCommand6` hook): for a cached track (its loop config's spare byte set; the loaded bank's marker and track id match, the reverb off) it keys the cache on voices 20-21, mutes the CD mix, sets the loop entry + 12 sectors, waits to the spare byte's frame, ReadN (one seek from the playing position; never SeekL first: the parked head drifts and the read's re-seek varied 5-13 frames), unmutes and keys the cache off when the drive is reading |

### Constraints

- The cache lives above the bank's normal limit, in the reverb's work area
  (0x7B7C0-0x80000), so the reverb must be OFF before the bank loads. Every
  stage with a cache has reverb depth 0 (checked by GDB), so nothing audible
  is lost. A new cached stage needs that check.
- A bank holds one cache (one program's tones 0 and 1). Two tracks in one
  stage need two banks: see Character sound banks.
- Resident module space is tight (`ULTIMATE.BIN free` in the build log).
- A bank DRA loads must declare (its VH's sample sizes) exactly the length
  DRA streams (the stage table's VB length, or the loader retries forever):
  a bigger bank needs its stage file to grow (the table follows the file,
  `include/lba_us.h`) and every other bank loaded in its place padded to it.

### CEN's banks (the Maria boss fights)

Both fights are in the Castle Center, so every bank DRA may load for CEN has
one size: VB `CACHE_TOP` (0x1F5B0), laid out as VH 4 sectors + VB, 67
sectors. The stage file `ST/CEN/SD_ZKCEN` holds the Saturn fight's cache
(VH 7200 bytes, programs 0-8), so CEN's stage table lengths follow it; the
PSP boss's banks are padded to the same VB with no cache (their VH, 8
programs, is 512 bytes shorter than the table's VH length: the rest of its 4
sectors is zeros, and `SsVabOpenHeadSticky` reads only the programs its
header counts).

| Bank | Loaded for | Cache |
|---|---|---|
| `ST/CEN/SD_ZKCEN` (`node/cen_sounds.ts cen`) | Saturn boss with the PSP / JP dub; every non-Alucard game | SD23 (`cen`), 33 kHz |
| `BIN/CENP.BIN` 0x60000 (`CENP_SD.bin`, `cenp-pad psp` in `build_cenp.sh`) | PSP boss, PS1 / PSP dub | none (padded) |
| `BIN/CENP.BIN` 0x81800 (`CEN_SD_PS1.bin`, a copy of SD_ZKCEN) | Saturn boss, PS1 dub | SD23 |
| `BIN/CENP.BIN` 0xA3000 (`CENP_SD_PS1.bin`) | nothing (cd.c gives the PSP boss the PSP dub's bank): retail size | none |
| `BIN/JP_SD.BIN` part CENP, sector 158 (`CENP_SD_JP.bin`, `cenp-pad jp`) | PSP boss, JP dub | none (padded) |

The other CEN sounds are unchanged (the cache takes only the blank padding
and the room above the retail size). `CEN_CACHE` (`cen_sounds.ts`) caps the
cache's rate (none: the highest that fits). CEN is in `g_XaCachedStages`, so
the reverb is off there with either fight's bank (with the PSP boss's, no
marker, it is CEN's stage id that keeps it off; CEN's reverb depth is 0).

The PSP fight's Blood Relations (a retail track) was given a cache too, cut
from the disc's XA, and decided against: its first join
comes 2:52 into the fight, and its retail timers would have changed for the
Sound mode and the Librarian's shop as well. It loops as retail.

### Calibration (per track)

Timing is in whole frames (16.7 ms). Get it right in two passes:
1. GDB (watching the joins) catches large errors, but DuckStation's
   stub only samples about every 5 frames.
2. A recording of the join (mono and stereo) mapped onto the reference
   (`join_map_fine.py`, 10 ms windows): a positive drift at the hand-back
   means the XA came back late (a gap: raise `CACHE_SEEK`, the read goes
   earlier), a negative one early (a repeat: lower it). About 15 ms a frame
   (the Saturn Richter's Entrance: 26 -> 34 ms late, 24 -> 64 ms late, 28
   seamless). Prefer a few ms late, under the cache's release.
Measured `CACHE_SEEK`: Garden 26, Hell Garden 26, Soul Prison 26, Cursed
Prison 24 (its loop is the shortest), the Saturn Richter's Entrance 28.
Not measured yet (first guess 26): the Saturn Maria boss (SD23).

## 2. Character sound banks

### Why

DRA loads one sound bank per stage. Some stages need a different bank for a
character or version: Richter's and Maria's NO3 has the horse's neigh over
Death's Alucard-only samples; Saturn Maria's Entrance music (the Soul
Prison's) and Saturn Richter's (Bloody Tears Remix 1) each need their own
loop cache in the NO3 / NP3 banks.

### How

- **The table** (`src/st/sel/mod_char_banks.h`, generated by
  `builder/node/char_banks.ts`): rows `{stage, who, vhOff, psp}`, the rows of
  a stage together, the most specific first, a default row (the stage's
  normal bank) last. `who` is a mask of player variants:

  | Bit | Variant |
  |---|---|
  | `MOD_WHO_ALUCARD` 1 | Alucard |
  | `MOD_WHO_RICHTER` 2 | Richter, PS1 costume |
  | `MOD_WHO_RICHTER_SAT` 4 | Richter, Saturn costume (`MOD_RIC_COSTUME2`) |
  | `MOD_WHO_MARIA_PSP` 8 | the PSP Maria (`MOD_MARIA_PSP`) |
  | `MOD_WHO_MARIA_SAT` 16 | the Saturn Maria |

  `vhOff`: the PS1-dub bank's sector. `psp`: the PSP-dub bank, in DRA's
  `Lba.name` encoding (its sector - `OFF_BIN_SFX_PSP` + 1; the JP dub falls
  back to it when its own table has no pair for it).
- **Applying it** (`src/characters/shared/char_banks.h` `ModCharBanksApply`): writes the
  matching row's `vhOff` and `name` into DRA's stage table (`g_StagesLba`, at
  a fixed address checked by the build). Called every frame SEL's menu runs
  (every way into a game passes there: new game, loaded save, game over) and
  every frame the pause menu (`charmenu`) runs (the costume / version switch).
  DRA itself has no character code for banks.
- **The banks on the disc**: `BIN/NO3RIDE.BIN` (the name is historical: it is
  the character bank file; the BIN directory is full, so no new file), parts
  of `MOD_NO3RIDE_SECTORS` (67) sectors, each a VH (4 sectors) + VB:

  | Part | Bank |
  |---|---|
  | 0, 1 | NO3 for Richter / Maria (the ride's neigh, the Soul Prison cache): PS1, PSP dub |
  | 2, 3 | NO3 for the Saturn Richter (the neigh, his cache): PS1, PSP |
  | 4, 5 | NP3 for the Saturn Richter (his cache): PS1, PSP |
  | 6, 7 | NP3 for the Saturn Maria (the Soul Prison cache at her NO3 one's 30 kHz): PS1, PSP |

  A variant's `cacheRate` caps its cache's rate, so a player hears the same
  quality in both dubs and both stages (the Saturn Richter 33 kHz, the Saturn
  Maria 30 kHz).

- **The build**: `gen_no3_sounds.py` (parts 0-1 base), `entrance_cache.ts`
  (the Soul Prison cache in NO3 / the ride / NP3: `src/no3_sounds.ts`
  `entranceNo3` / `entranceCached`), `gen_psp_sfx.py` (part 1, the PSP
  dub's), then `node/char_banks.ts`: each variant in `src/char_banks.ts`
  `VARIANTS` is a source bank (PS1 and PSP) with its cache swapped
  (`replaceCache`), appended to `NO3RIDE.BIN`; it writes the table header.
- **The release builder** (`src/build.ts`) runs the same code: `no3_sounds`
  and `np3_sounds` add the Soul Prison cache, `psp_sfx` makes part 1 from the
  NO3 bank on the disc being built, `char_banks` (the last file converter)
  makes parts 2 on from the ride parts, NP3's bank and `SFX_PSP.BIN` on that
  disc; the manifest's `charBanks` carries `MOD_PSP_SFX_NP3` and
  `MOD_NO3RIDE_SECTORS`.

### Adding a variant

1. Add it to `src/char_banks.ts` `VARIANTS` (stage, who mask, source, cache key).
2. If it has a cache: the track in `gen_saturn_music.py` `CACHE` (+ `CACHE_SEEK`).
3. If its stage is new to the cache: add it to `xa_loop.c`
   `g_XaCachedStages` (reverb off there) after checking its reverb depth.
4. `make_hollow.ts` `partsOf` / `PART_SPANS`: the new parts (they are made
   from the player's disc).
5. Run the regression tests below.

### Rules

- Any new way to change character or version mid-game must call
  `ModCharBanksApply()` before the next stage load.
- A bank variant must stay a copy of its stage's bank for the same dub (only
  the cache / the neigh differ), or that character hears other enemy sounds.

## 3. Regression tests (sound banks / loop cache)

Run after changing any file above. "Join" = the loop point heard in game, in
mono and stereo; record it if anything sounds off.

| # | Test |
|---|---|
| 1 | Garden, Hell Garden, Soul Prison, Cursed Prison: a join each |
| 2 | Saturn Maria: NO3 and NP3 Entrance joins; the horse neigh at NO3's gate |
| 3 | Saturn Richter: NO3 and NP3 Entrance joins; the neigh |
| 4 | PS1-costume Richter and the PSP Maria: NO3 neigh and hoofbeats, NP3 sounds, retail music |
| 5 | Alucard: NO3 prologue (Death's lines and sounds) and NP3 sounds, PS1 and PSP dubs |
| 6 | Enemy voices in NO3 / NP3 with the PSP and JP dubs, as Saturn Richter and as Alucard |
| 7 | Load a save of each character into NO3 / NP3 (not a save state) |
| 8 | Saturn Richter game, quit to the title, new Alucard game: Alucard's NO3 bank (Death's lines) |
| 9 | Pause-menu costume / version switch (Richter, Maria), then enter NO3 / NP3 |
| 10 | Game over, continue as the Saturn Richter into NO3 / NP3 |
| 11 | Sound mode: every cached track plays (plain loop) |
| 12 | Vanilla build still matches (`make` without the mod) |
| 13 | Maria boss fights (Alucard, CEN): Saturn boss and PSP boss, each with the PS1, PSP and JP dubs: the Saturn fight's join (SD23 at 9.01 + 61.72 s), the PSP fight's retail music, her voice and sounds, and CEN's other sounds |
| 14 | CEN as Richter / Maria (the default bank, SD23's cache unused): its sounds |

## 4. Open items

- Done (2026-11-29): the release builder makes all of this from the
  player's discs. `src/xa_cache.ts` cuts the cache WAVs (the Cursed Prison's
  and the Maria boss's from its own encode, the jump included);
  `stage_sounds`, `cen_sounds` (`cenPadded` with SD23's cache; `cenp_sounds`
  pads the PSP / JP banks with none), `no3_sounds`, `np3_sounds` and the new
  `char_banks` converter put them in their banks as the build does;
  `make_hollow.ts` runs the file converters as the builder does (in its
  order, each one's outputs on the image before the next, so `psp_sfx` and
  `char_banks` read the banks the converters before them made, not the
  finished disc). Tests: `node/test_xa_cache.ts`, `node/test_char_banks.ts`,
  and `make_release.sh` (the builder's disc identical to the build's).
- Candidates for the character bank table, not moved yet: CEN's banks for
  the Maria boss option (`cd.c` `OFF_BIN_CENP`; keyed on an option and the
  dub, with a JP-dub branch); dropping the Soul Prison cache from Alucard's
  NO3 / NP3 banks.
