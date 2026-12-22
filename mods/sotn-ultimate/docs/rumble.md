# DualShock rumble

How the mod decides what makes a DualShock rumble. Read this before changing
any of: `src/input/rumble.c`, `src/input/pad.c`,
`tools/gen_sfx_rumble.py`, `tools/builder/src/sfx_rumble.ts`.

## 1. The pieces

| Piece | What it does |
|---|---|
| `src/input/pad.c` | the controller port driver: reads controller 1 itself once per frame of play, maps a DualShock's motors (0x43 / 0x4D / 0x43) and sends `g_RumbleSmall` (0 / 0xFF) and `g_RumbleBig` (0..255) with each poll. Out of play and while a save room uses the card: nothing (`RumbleReset`) |
| `src/input/rumble.c` | `RumbleUpdate`, once per frame before the poll: the sounds queued this frame (`g_SfxRingBuffer`, read before DRA's `ExecSfx` drains it) and the player's hit reaction -> up to 4 playing patterns (slot 0 the hit's) -> the motors. Large motor: `1 - (1 - a)(1 - b)...` of the slots, small motor: on if any slot's step has it. Extra settings' Rumble row (`MOD_ULT_RUMBLE_ON`) turns both off |
| `tools/gen_sfx_rumble.py` | the sound patterns, at build time, from the banks on the disc being built -> `build/us/mod/resident/rumble_sfx.h` (+ `rumble_sfx.txt`: every id looked at, why it rumbles or not, its features). `--config`: its code-derived settings as JSON |
| `tools/builder/src/sfx_rumble.ts` | the same for the release builder (converter `sfx_rumble`, from the player's discs: the arrays are array spans of `BIN/ULTIMATE.BIN`; the settings ride in the manifest's `rumble`) |
| `tools/builder/node/test_sfx_rumble.ts` | parity: the TypeScript output against the build's `rumble_sfx.h`, from the build files, or (argument) from a built disc image as the builder reads it |

No game data is in the repo or the patch: the patterns are made from the
player's own discs (the build's, the builder's).

## 2. Sound rumble (`gen_sfx_rumble.py`)

### Contexts

A sound id plays from the bank loaded for its vab, so patterns are kept per
"context" (`CTX_FIXED`, the same order as `rumble.c`'s `CTX_*`):
common bank (vab 0), Alucard / Richter / the Saturn Maria's player banks
(vab 1; the PSP Maria's is her voice only: none), vab 2 (the 7 familiars for
Alucard, the prologue Maria's bank for Richter and the PSP Maria, the
Saturn Maria's second bank), CEN with the PSP boss Maria, then one context
per distinct stage bank (`lba_stage.c`'s rows; the mod's Saturn stages TE1-4,
NO3, NP3, CEN read from `build/us`). `g_RumbleSfxStage[g_StageId]` picks the
stage's. Stage contexts only hold the ids their overlay sources (and what
they include) name. A script id (vabid 9) belongs to the highest vab its
notes use.

Bank variants that only change voices (the PSP / JP dubs, the character
banks' copies with another loop cache or the neigh) share their stage's
context: their other sounds are the same samples.

### Voices and UI never rumble

1. Names (`VOICE_NAMES`, `UI_NAMES` on `include/sfx.h`): `SFX_VO_*`, every
   `*_PAIN`, `*_GRUNT`, `*_YELL`, `*_SCREAM(S)`, `*_LAUGH`, `*_TAUNT`, `*_HURT`,
   `*_ROAR`, `*_HOWL`..., the bosses' attack shouts and lines; `SFX_UI_*`,
   `SFX_DEBUG_*`, cursor / name entry.
2. The Saturn Maria's voice ids (`build/us/mod/mar/mar_sfx.h`, `MAR_VOICE`)
   in her contexts.
3. Data: every tone the PSP dub re-voices. Each context with a PSP-dub copy
   (`ALK_PSP.BIN`, `RIH_PSP.BIN`, `MARIA_SD_PSP.BIN`, `SFX_PSP.BIN`'s stage
   and familiar banks, `CENP.BIN`'s boss banks) compares its banks tone by
   tone: a different sample or volume is a voice (player grunts, the bosses',
   enemies' and familiars' voices). An id that keys such a tone has no
   pattern. Compared only when the copy has the same programs, sample count
   and VB size.

Dialog is XA and never involved.

### Rendering and measures

Per id and context: the note the game keys (sfx table `g_SfxData` and
scripts `g_SfxScripts` read from the disc's `DRA.BIN`): the sample decoded
(PS-ADPCM, loops followed), at the SPU pitch of its note (integer
semitone table), the tone's ADSR simulated (held), scaled by entry x tone x
program x bank volume. Script notes at their frames, power-summed. Per 60 Hz
frame the RMS level (`renderFrames` frames). Over the loudest 0.4 s:

- `lf`: low-frequency share, two box filters of `0.443 x rate / lfHz`
  samples (in real Hz at the note's pitch)
- brightness: from the first difference's energy (`thinHz`)
- periodicity `H`: normalised autocorrelation at ~11 kHz, pitch 70-1000 Hz,
  past the first zero crossing, median of up to 6 windows

All of it is integer or double `+ - * / sqrt` in a fixed order: the
TypeScript port is byte-identical.

### Decision (`TUNING`)

| Rule | Knob |
|---|---|
| held: a looping sample still at `heldRatio` of its peak at the end | `heldRatio` 0.25 |
| tonal (voice-like, chimes, jingles): `H >= hVoice`, except a thud: pitch < `thudHz` and `lf >= thudLf` | 0.55, 200 Hz, 0.4 |
| thin: brightness > `thinHz` and `lf < thinLf` | 4000 Hz, 0.05 |
| strength = `(sqrt(peak) - sqrt(level0)) / (sqrt(level1) - sqrt(level0))`, weight = `weightFloor + (1 - weightFloor) x min(1, lf / weightLf)`; rumbles if strength x weight >= `minScore` | 0.063, 0.5, 0.35, 0.35, 0.30 |
| large motor per frame: `min(1, sqrt(level / level1)) x weight x onset`, onset 1 at the attack settling to `sustain` (x `onsetDecay`/15 a frame); off below `bigCut`, else `bigMin`..255, 16 levels | 0.20, 0x50, 0.5, 14 |
| small motor: the first `smallFrames` frames when the peak is within 2 frames of the start and 6 frames later the level is <= `smallDrop` of it | 3, 0.3548 (-9 dB) |
| length cap | `maxFrames` 40 |

Patterns: 1 byte a step, `level << 4 | small << 3 | frames - 1` (large motor
= level x 17), 0 ends; deduplicated. Keys: 3 bytes (sound index 10 bits,
pattern offset 14 bits), sorted by context; `g_RumbleSfxCtx` = each
context's first key.

At run time a pattern is scaled by the sound's queued volume (its distance
falloff for positional sounds); the same id queued again restarts its slot.

## 3. Hit rumble (`rumble.c`)

From the player's hit reaction, not the damage or the grunt: the same
reaction rumbles the same at any level. All four players set the same steps
on a hit (Alucard `src/dra/71830.c` `AlucardHandleDamage`, Richter and the
Saturn Maria `src/ric/pl_steps.c` `RicStepHit`, the PSP Maria
`src/maria/pl_steps.c` `MarStepHit`); `RumbleUpdate` starts `g_RumbleHit*` on
the frame the player enters the step:

| Step / step_s | Reaction | Pattern |
|---|---|---|
| 10 / 6 | flinch standing (damage kind 2) | `g_RumbleHitFlinch` |
| 10 / 7 | hit crouching | `g_RumbleHitCrouch` |
| 10 / 1 | knocked back and up (kinds 3, 16-18, in the air, thunder) | `g_RumbleHitKnock` |
| 10 / 2, 15 | blown away (kinds 4, 5) | `g_RumbleHitLaunch` |
| 43 | Alucard hit in the Axe Armor | `g_RumbleHitKnock` |
| 11 | turned to stone (Alucard) | `g_RumbleHitStone` |
| 12 | grabbed by a boss | `g_RumbleHitGrab` |
| 16, 13 | killed (13: Alucard drowning) | `g_RumbleHitDeath` |

Which reaction a hit gets is the game's choice: for damage kinds 0 / 1 it
picks 2, 3 or 4 by the damage against max HP (`src/dra/5D5BC.c`
`HandleDamage`), so a stronger character may flinch where a weaker one is
knocked back, and rumbles accordingly. Hits with no reaction (defence >= 100,
absorbed, guarded) do not rumble.

## 4. Tests

- `node --no-warnings mods/sotn-ultimate/tools/builder/node/test_sfx_rumble.ts`
  (and with the built image as argument): IDENTICAL.
- In game: an explosion, a heavy door / stone move, a stomp (rumble); a
  menu cursor, an item pickup jingle, a pain grunt, a boss line, footsteps
  (none); each hit reaction once per character; the Rumble row off.
