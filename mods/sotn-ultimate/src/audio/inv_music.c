// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): the System screen's Music
// popup (src/pause_menu/sysopt.c, src/pause_menu/charmenu.c), Ultimate balance.
//
// Reverse OST (game_mod.h MOD_ULT_INV_MUSIC_OFF): seven inverted areas play
// their first-castle counterpart's track instead of the Final Toccata / the
// Lost Painting; the others keep theirs: the Reverse Entrance (the Final
// Toccata), the Anti-Chapel (the Lost Painting), the Cave, the Reverse
// Colosseum, the Hell Garden and the Soul Prison.
// Written into DRA's stage table every frame of play, so a new game, a
// loaded save and a live change all take effect (DRA reads the table when a
// stage loads, src/dra/5087C.c ModStageMusic); the inverted boss rooms read
// it back when they restore their area's track (MOD_STAGE_MUSIC: rbo1,
// rbo4, rbo7, st/rnz1). Changed in the menu, the track playing in one of
// those areas changes when the menu closes.
//
// Save music (MOD_ULT_SAVE_MUSIC_OFF): leaving a save room or a clock room, a
// boss room's victory, and coming back through a loading room to an area
// with the same track resume the track where it stopped instead of
// restarting it. See ModSaveMusic, ModPlaySfx and ModStageMusicResume.
#include <game.h>
#include <sfx.h>
#include "../../../../src/dra/menu.h" // MENU_STEP_EXIT_BEGIN

extern Lba g_StagesLba[];
// DRA (src/dra/dra.h Cmd14, dra_bss.h): the retail suspend / resume of the
// XA (SET_UNK_10 saves its place in a slot, SET_XA_PLAYBACK goes back to
// it), as the pause menu uses it
typedef struct {
    u8 cdLoc[8];
    s32 unk8;
    s16 unkc; // the track (g_PlayingXaBgmId)
    u8 unke;
} ModXaSlot;
extern ModXaSlot D_8013B5F4[2];
extern u8 g_CdSoundCommand16; // the slots in use
extern bool D_80137598;       // 5087C.c: in a save room (func_801042C4)
void func_801042C4(s32 arg0); // 62DEC.c: a save room's entry
void func_800E414C(void);     // game_handlers.c: a loading room's exit
u32 ModStageMusic(void);      // 5087C.c: the stage's track
extern s32 prevMusicId;       // menu.c: the track the menu's exit restores
void FlushCache(void);        // main.exe (config/symbols.us.txt)
extern s16 g_PlayingXaBgmId;  // the XA track playing (its id - 0x300)
extern const u32 g_ModXaConfigCount; // xa_loop.c (its header has the table)
#define MOD_IS_XA(id) ((u32)((id) - 0x301) < g_ModXaConfigCount - 1)

// the options on this frame (their MOD_ULT_*_OFF bits; 0 outside the
// Ultimate balance), read once in ModInvMusic
static u8 g_ModMusic = 0;
#define INV_ON (g_ModMusic & MOD_ULT_INV_MUSIC_OFF)
#define SAVE_ON (g_ModMusic & MOD_ULT_SAVE_MUSIC_OFF)

// each area and its own (retail) track
static const u16 g_ModInvMusic[][2] = {
    {STAGE_RNO0, MU_FINAL_TOCATTA}, // Black Marble Gallery
    {STAGE_RNO1, MU_FINAL_TOCATTA}, // Reverse Outer Wall
    {STAGE_RLIB, MU_LOST_PAINTING}, // Forbidden Library
    {STAGE_RNO2, MU_FINAL_TOCATTA}, // Death Wing's Lair
    {STAGE_RNO4, MU_LOST_PAINTING}, // Reverse Caverns
    {STAGE_RNZ0, MU_FINAL_TOCATTA}, // Necromancy Laboratory
    {STAGE_RNZ1, MU_FINAL_TOCATTA}, // Reverse Clock Tower
};

// the option as it was last frame (-1: not yet seen)
static s8 g_ModInvMusicWas = -1;

static void ModInvMusicOrder(void) {
    s32 on = INV_ON != 0;
    const u16* e;
    u32 old, new;
    Lba* row;

    for (e = g_ModInvMusic[0]; e < g_ModInvMusic[LEN(g_ModInvMusic)]; e += 2) {
        row = &g_StagesLba[e[0]];
        old = row->musicId;
        new =
            on ? g_StagesLba[e[0] & ~STAGE_INVERTEDCASTLE_FLAG].musicId : e[1];
        row->musicId = new;
        // changed in the menu while the area's track plays: the menu's
        // exit resumes nothing (stopMusicFlag) and the engine's first frame
        // starts the new one (5087C.c, D_8006BB00 back to 0), as sysopt.c
        // does for the familiar's song on a Dub change. The exit takes
        // currentMusicId from prevMusicId (menu.c MENU_STEP_EXIT_12)
        if (on != g_ModInvMusicWas && g_ModInvMusicWas >= 0 &&
            g_StageId == e[0] &&
            (currentMusicId == old || prevMusicId == old) &&
            !(D_8003C708.flags & (FLAG_UNK_40 | FLAG_UNK_20))) {
            prevMusicId = currentMusicId = new;
            stopMusicFlag = 1;
            D_8006BB00 = 1;
        }
    }
    g_ModInvMusicWas = on;
}

// Save music, the save rooms and the clock rooms. A save room's entry
// (func_801042C4) stops the music with PlaySfx(SET_STOP_MUSIC), losing its
// place. With the option on, that one instruction (`li a0, SET_STOP_MUSIC`,
// the call's delay slot) is made SET_UNK_10 in RAM, so the track is
// suspended instead and its place kept; with it off (and in every other
// balance) it is put back, so DRA stays retail. The Marble Gallery's clock
// rooms (src/st/no0/clock_room.c, src/st/rno0/e_clock_room.c) do the same
// in their own code (their entry: stopMusicFlag set with currentMusicId 0).
// On the way out (the room exit, MENU_STEP_EXIT_BEGIN, which would restart
// the stage's track from the top) the track is resumed instead, when the
// slot holds it (else the retail restart happens: another track, the option
// turned on inside). Only after one of those entries: the slots outlive the
// pause menu's resume, so an older one could hold the track at an earlier
// place. A room left straight for another stage restarts the new stage's
// track as before.
static u32* g_ModStopLi = NULL; // (1: not found)
static u32* g_ModFadeLi = NULL; // (1: not found)
static u8 g_ModSavePending = 0;
static u8 g_ModSaveRoomWas = 0;
static u8 g_ModStopRise = 0; // stopMusicFlag set this frame
static u8 g_ModStopWas = 0;

// `li a0, retail` in fn's first 128 instructions made `li a0, SET_UNK_10`
// while the option is on, put back otherwise (*at: where; 1 not found)
static void ModMusicLi(u32** at, void* fn, u32 retail) {
    u32* p = *at;

    if (!p) {
        p = fn;
        while (*p != (0x34040000 | retail)) {
            if (++p == (u32*)fn + 128) {
                p = (u32*)1;
                break;
            }
        }
        *at = p;
    }
    retail |= 0x34040000;
    if (SAVE_ON) {
        retail = 0x34040000 | SET_UNK_10;
    }
    if (p != (u32*)1 && *p != retail) {
        *p = retail;
        FlushCache();
    }
}

static void ModSaveMusic(void) {
    u32 id;

    ModMusicLi(&g_ModStopLi, func_801042C4, SET_STOP_MUSIC);
    // entered (suspended): a save room, or a clock room
    if ((D_80137598 && !g_ModSaveRoomWas) ||
        (g_ModStopRise && currentMusicId == 0 &&
         (g_StageId & ~STAGE_INVERTEDCASTLE_FLAG) == STAGE_NO0)) {
        g_ModSavePending = 1;
    }
    g_ModSaveRoomWas = D_80137598;
    if (!stopMusicFlag || !SAVE_ON) {
        g_ModSavePending = 0; // (the music is back, or the option off)
        return;
    }
    if (g_ModSavePending && g_GameEngineStep == Engine_3 &&
        g_MenuStep == MENU_STEP_EXIT_BEGIN && !g_IsUsingCd &&
        g_CdSoundCommand16) {
        g_ModSavePending = 0;
        id = ModStageMusic();
        if (D_8013B5F4[g_CdSoundCommand16 - 1].unkc == (s16)(id - 0x300)) {
            currentMusicId = id;
            stopMusicFlag = 0;
            PlaySfx(SET_XA_PLAYBACK);
        }
    }
}

// Save music, the boss rooms (and any stage code that changes the music),
// and the loading rooms:
// the stage's code fades the area's track out (SET_UNK_90) or starts
// another track over it (a boss theme), then asks for the area's track
// again after the fight, which plays it from the top. With the option on,
// g_api.PlaySfx (the stage overlays' way to DRA's PlaySfx) is wrapped: from
// a stage entity, the first such change suspends the track playing instead
// (SET_UNK_10, its place saved in a slot); asking for that same track again
// resumes it (SET_XA_PLAYBACK). The slot is copied aside as soon as it is
// written, because a retail track's start (the boss theme) clears the
// slots (sound.c, configs below 0x40) and the pause menu may reuse one.
// A boss room is a stage of its own, and a stage change stops the music:
// - a loading room's exit fades it out first (func_800E414C, SET_UNK_80),
//   which the option makes a suspend too (ModMusicLi);
// - a boss room's door (5087C.c FindBossTeleport) goes straight to
//   Play_PrepareNextStage, whose fade out and MuteSound end the track in
//   one frame. With a track playing there, the stage change is held
//   (g_GameStep MOD_PLAY_HOLD: HandlePlay has no case for it; the sound
//   runs from the main loop) while it is suspended, about a quarter of a
//   second, then goes on.
// The stage load after it starts the stage's track again (5087C.c
// Engine_Init), which resumes it instead when it is that track
// (ModStageMusicResume). A track DRA starts again itself, another area's
// track, a new game or load, or the option turned off forget it
static void (*g_ModPlaySfxReal)(s32) = NULL;
static s16 g_ModBossXa = 0; // the track suspended (its id - 0x300; 0 none)
static ModXaSlot* g_ModBossSlot = NULL; // the slot its suspend writes
static u8 g_ModBossCopied = 0;
static ModXaSlot g_ModBossCopy = {{0}, 0, 0, 0};
#define MOD_PLAY_HOLD 0x7F        // the stage change held (a g_GameStep)
static u8 g_ModHold = 0;          // its frames
static Lba* g_ModQuietRow = NULL; // the stage row made MU_NO_AUDIO, a frame
static u32 g_ModQuietTrack = 0;   // its track
// the pause menu (1: open, 2: open with no track playing)
static u8 g_ModMenuXa = 0;

// the suspend just issued (by the wrapper or a loading room) of the track
// playing: its slot (the one CdSoundCommand12 writes, sound.c) is marked
// and copied once written
static void ModBossSuspended(void) {
    g_ModBossSlot =
        &D_8013B5F4[g_CdSoundCommand16 >= 2 ? 0 : g_CdSoundCommand16];
    g_ModBossSlot->unkc = -1; // (written when the suspend has run)
    g_ModBossXa = g_PlayingXaBgmId;
    g_ModBossCopied = 0;
}

// the suspended track back from its copy (SET_XA_PLAYBACK reads the last
// slot); returns the command to send
static s32 ModBossResume(void) {
    D_8013B5F4[0] = g_ModBossCopy;
    g_CdSoundCommand16 = 1;
    g_ModBossXa = 0;
    return SET_XA_PLAYBACK;
}

void ModVesselSfx(s32 id); // vessel.c: a Heart Vessel's pickup sound

static void ModPlaySfx(s32 id) {
    s32 xa = MOD_IS_XA(id) ? id - 0x300 : 0;

    ModVesselSfx(id);
    if (SAVE_ON && g_CurrentEntity >= &g_Entities[STAGE_ENTITY_START]) {
        if (!g_ModBossXa) {
            if (g_PlayingXaBgmId &&
                (id == SET_UNK_90 || (xa && xa != g_PlayingXaBgmId))) {
                ModBossSuspended();
                g_ModPlaySfxReal(SET_UNK_10);
                if (id == SET_UNK_90) {
                    return; // (the suspend fades it out)
                }
            }
        } else if (xa == g_ModBossXa && g_ModBossCopied) {
            id = ModBossResume();
        }
    }
    g_ModPlaySfxReal(id);
}

static void ModBossMusic(void) {
    u32 id;

    if (g_api.PlaySfx != (void*)ModPlaySfx) {
        g_ModPlaySfxReal = (void (*)(s32))g_api.PlaySfx;
        g_api.PlaySfx = (void*)ModPlaySfx;
    }
    ModMusicLi(&g_ModFadeLi, func_800E414C, SET_UNK_80);
    // The pause menu suspends the track playing into a slot and its exit
    // resumes the last slot (menu.c, SET_UNK_10 / SET_XA_PLAYBACK). Opened
    // with none playing while the slot holds a track this suspended (a
    // stage's fade: the confessional's bells, a boss room's quiet), its exit
    // resumed that one over the stage's own sound (2026-12-09, the
    // confessional, GDB). The slot is hidden from it (it is copied aside:
    // asking for the track again still resumes it)
    if (g_GameEngineStep == Engine_Menu) {
        if (!g_ModMenuXa) {
            g_ModMenuXa = g_PlayingXaBgmId ? 1 : 2;
        }
        if (g_ModMenuXa == 2 && g_ModBossXa && g_ModBossCopied &&
            g_CdSoundCommand16) {
            g_CdSoundCommand16 = 0;
        }
    } else {
        g_ModMenuXa = 0;
    }
    if (g_ModQuietRow) { // (ModStageMusicResume's frame is over)
        g_ModQuietRow->musicId = currentMusicId = g_ModQuietTrack;
        g_ModQuietRow = NULL;
    }
    if (g_GameStep == MOD_PLAY_HOLD) {
        // until the suspend has run (its slot written), at most 2 s
        if ((g_ModBossCopied ||
             (g_ModBossXa && g_ModBossSlot->unkc == g_ModBossXa)) ||
            ++g_ModHold > 120) {
            g_GameStep = Play_PrepareNextStage;
        }
    } else if (SAVE_ON && g_GameStep == Play_PrepareNextStage && !g_ModBossXa &&
               g_PlayingXaBgmId && !D_80097C98) {
        ModBossSuspended();
        PlaySfx(SET_UNK_10);
        g_ModHold = 0;
        g_GameStep = MOD_PLAY_HOLD;
    }
    if (!SAVE_ON || g_GameStep == Play_Reset) {
        g_ModBossXa = 0;
    }
    // a loading room's exit (stopMusicFlag set with its fade, now a
    // suspend) while a track plays
    if (g_ModStopRise && !g_ModBossXa && g_PlayingXaBgmId &&
        (D_8003C708.flags & FLAG_UNK_40)) {
        ModBossSuspended();
    }
    if (!g_ModBossXa) {
        return;
    }
    if (!g_ModBossCopied) {
        if (g_ModBossSlot->unkc == g_ModBossXa) {
            g_ModBossCopy = *g_ModBossSlot;
            g_ModBossCopied = 1;
        } else if (
            g_GameEngineStep == Engine_Init && g_GameStep == Play_Default) {
            g_ModBossXa = 0; // (never written: nothing to resume)
        }
        return;
    }
    if (g_PlayingXaBgmId == g_ModBossXa) {
        g_ModBossXa = 0; // (DRA started it again itself)
        return;
    }
    // ModStageMusicResume: a stage's first frame, before Engine_Init plays
    // its track. Its own track: resumed. For that frame the stage's row
    // holds MU_NO_AUDIO (as a boss stage's), so that Engine_Init plays
    // nothing over it: SET_XA_PLAYBACK gives up while a track counts as
    // playing (sound.c CdSoundStartXaPlayback), so it can't be marked so.
    // Another track (another area): forgotten. A boss stage (no track):
    // kept for the fight's end. Not while the stage is loading (the engine
    // step is Engine_Init from Play_PrepareNextStage on): the CD reads its
    // files, the XA would stop there
    if (g_GameEngineStep == Engine_Init && g_GameStep == Play_Default) {
        id = ModStageMusic() - 0x300;
        if (id == g_ModBossXa) {
            g_ModQuietRow = &g_StagesLba[g_StageId];
            g_ModQuietTrack = g_ModQuietRow->musicId;
            g_ModQuietRow->musicId = MU_NO_AUDIO;
            PlaySfx(ModBossResume());
        } else if (MOD_IS_XA(id + 0x300)) {
            g_ModBossXa = 0;
        }
    }
}

void ModInvMusic(void) {
    g_ModMusic =
        MOD_MINIMAP_GAME()
            ? ~MOD_ULT_FLAGS2 & (MOD_ULT_INV_MUSIC_OFF | MOD_ULT_SAVE_MUSIC_OFF)
            : 0;
    g_ModStopRise = stopMusicFlag && !g_ModStopWas;
    g_ModStopWas = stopMusicFlag != 0;
    ModInvMusicOrder();
    ModSaveMusic();
    ModBossMusic();
}
