// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: the music's loop cache.
//
// The PS1 player loops an XA track by seeking back to its loop entry
// (src/dra/sound.c CdSoundCommand6): the stream stops for the seek, ~0.47 s.
// The Saturn plays the same music gapless: its player keeps ~1.1 s of the
// ADPCM in a RAM ring (src/saturn/satz/nonmatching/zero.c PCM_RING_SIZE)
// while the drive seeks. Here a cached track's loop start sits in its
// stage's sound bank (mods/sotn-ultimate/tools/gen_saturn_music.py CACHE,
// builder/src/stage_sounds.ts CACHE_PROG): at the loop the SPU plays it on
// voices 20-21 (unused in these stages), the drive seeks to the loop entry
// plus the cache's length (the config's cd_addr), the read starts as the
// cache runs out, and the cache fades into the XA.
//
// The cache sits past the stage bank's retail limit, in the reverb's work
// area: in these stages the reverb type is set to 0 (its work area moves to
// the RAM's end; their reverb depth is 0, so nothing is heard of it) before
// their bank loads, and back to the boot's Studio B, cleared, elsewhere.
#include <game.h>
#include <disk.h> // CdStep_None
#include <psxsdk/libspu.h>
#include <psxsdk/libsnd.h>
#include <sfx.h> // MONO_SOUND
#include "../../../../src/dra/mod_xa_music.h"

// the XA configs, retail's and the mod's: the track ids 0x301 up to 0x300 +
// this (inv_music.c, which can't include the header: it holds the table)
const u32 g_ModXaConfigCount = MOD_XA_RETAIL_CONFIGS + MOD_XA_CONFIGS;
// builder/src/stage_sounds.ts CACHE_NOTE (its tones: the bank's last
// program, addCache)
#define XA_CACHE_NOTE 60
#define XA_CACHE_VAB 3 // the stage bank
// (the read's lead before the cache's pick-up point is per track: the loop
// config's spare byte holds the frames to wait, gen_saturn_music.py
// CACHE_LEAD)

extern u8 DoCdCommand(u_char com, u_char* param, u_char* result);
extern void MakeCdLoc(u32 address, CdlLOC* cd_loc);
extern void AdvanceCdSoundCommandQueue(void);
extern void SetReverbDepth(short depth);
extern volatile u8 g_CdSoundCommandStep;
extern u8 D_801390A0;
extern s16 D_8013845C;
extern s16 g_QueuedXaBgmId;
extern s16 g_PlayingXaBgmId;
extern s32 g_CurCdPos;
extern s32 D_8013AE90;
extern s32 D_8013AEF4;
extern u8 g_CdCommandResult[8];
extern CdlLOC D_8013B640;
extern u8 g_ReverbDepth;
extern u8 D_801390A8; // the sound mode (MONO_SOUND / STEREO_SOUND)
extern const XaMusicConfig g_ModXaMusicConfigs[];
extern short SsUtKeyOffV(short voice);

static s32 g_XaCacheT0 = 1;   // the cache's key-on (VSync count)
static s32 g_XaReverbOff = 0; // this module switched the reverb off

// the stages whose bank holds a loop cache (gen_saturn_music.py CACHE; and
// Saturn Maria's Entrance music, the Soul Prison's, src/dra/5087C.c
// ModStageMusic: its cache in NO3's / NP3's banks,
// builder/node/entrance_cache.ts; the Saturn Maria boss fight's, SD23, in
// CEN's bank, builder/src/stage_sounds.ts cenPadded. The PSP boss's bank
// has none: CEN keeps the reverb off for either, its reverb depth is 0)
// (the Skeleton Leader's boss stage, MOD_STAGE_SLB: his theme's, SD2B, in
// its own bank; its reverb depth is the global one, as everywhere: XA tracks
// never set it, only sequences, sound.c PlaySeq)
static const u8 g_XaCachedStages[] = {
    MOD_STAGE_GDN, MOD_STAGE_PRS, MOD_STAGE_RGDN, MOD_STAGE_RPRS,
    STAGE_NO3,     STAGE_NP3,     STAGE_CEN,      MOD_STAGE_SLB,
};

// the current stage is one of them
static s32 ModXaCachedStage(void) {
    s32 i;

    for (i = 0; i < LEN(g_XaCachedStages); i++) {
        if (g_XaCachedStages[i] == g_StageId) {
            return 1;
        }
    }
    return 0;
}

// the loaded stage bank holds a cache (builder/src/stage_sounds.ts
// CACHE_MARK, "XAC1" in its header's reserved1)
extern u8* _svm_vab_vh[];
#define XA_CACHE_MARK 0x31434158

// ModResFrame, every frame (stage loads too): the reverb off in a cached
// stage (its g_StageId is set before its bank loads) and while a cached bank
// is loaded (a loading room's g_StageId is another stage's, with the bank
// still there: that cleared the Soul Prison's cache); back on, cleared, once
// another bank has loaded
void ModXaReverb(void) {
    u8* vh = _svm_vab_vh[XA_CACHE_VAB];
    s32 cached =
        ModXaCachedStage() || (vh && *(u32*)(vh + 0x1C) == XA_CACHE_MARK);
    // (switching it off isn't enough: the unit keeps running, writing its
    // work area, only its output muted. Type 0 moves the work area to the
    // RAM's last bytes, past the cache; as at boot when leaving)
    if (cached && !g_XaReverbOff) {
        SsUtSetReverbType(SS_REV_TYPE_OFF);
        g_XaReverbOff = 1;
    } else if (!cached && g_XaReverbOff && g_CdStep == CdStep_None &&
               SsVabTransCompleted(SS_IMEDIATE) == 1) {
        // (never during a load: a bank arrives in blocks, idle between
        // them; the clear's transfer there hung the loader)
        SsUtSetReverbType(SS_REV_TYPE_STUDIO_B);
        SpuClearReverbWorkArea(SS_REV_TYPE_STUDIO_B);
        SsUtReverbOn();
        g_XaReverbOff = 0;
    }
}

// CdSoundCommand6 (the seek to a track's loop entry): 1 = this module runs
// it (a cached track in its stage), 0 = the retail steps
s32 ModXaLoop(void) {
    s32 id = g_CdSoundCommandStep ? D_8013845C : g_QueuedXaBgmId;
    const XaMusicConfig* c;
    s32 vol;

    u8* vh = _svm_vab_vh[XA_CACHE_VAB];
    s32 prog;

    // (a cached track: its loop config has a read frame, its spare byte;
    // the loaded bank with a cache; the reverb off)
    c = &g_ModXaMusicConfigs[id + 1 - MOD_XA_RETAIL_CONFIGS];
    // (and the bank's cache this track's: its VabHdr reserved0, a costume
    // switched with another's bank still loaded)
    if (id < MOD_XA_RETAIL_CONFIGS || !c->unk22f || !g_XaReverbOff ||
        *(u32*)(vh + 0x1C) != XA_CACHE_MARK || *(u16*)(vh + 0x10) != id) {
        return 0;
    }
    switch (g_CdSoundCommandStep) {
    case 0:
        D_801390A0 = 1;
        D_8013845C = g_QueuedXaBgmId;
        // (the configs are the plain retail loop's: the XA picks up
        // CACHE_SECTORS into the loop, the cache plays those; plus the
        // track's extra sectors, its intro config's spare byte)
        MakeCdLoc(c->filter_channel_id + c->cd_addr + 150 +
                      MOD_XA_CACHE_SECTORS * 8 + c[-1].unk22f + g_CurCdPos,
                  &D_8013B640);
        // the cache: left / right hard-panned, its samples boosted to the
        // XA's level (gen_saturn_music.py CACHE_BOOST). In mono (the game's
        // SetMonoStereo: SsSetMono, the CD's sides mixed) each voice plays on
        // both sides: about twice as loud, so lower. Both set from the
        // cache / XA level measured on recordings (2026-11-25; mono: 1.24 at
        // 90, 0.835 at 82 -> 85; stereo 0.977 at 116 -> 117)
        vol = D_801390A8 == MONO_SOUND ? 85 : 117;
        // (the bank's last program: its VabHdr ps - 1)
        prog = *(u16*)(vh + 0x12) - 1;
        SsUtKeyOnV(20, XA_CACHE_VAB, prog, 0, XA_CACHE_NOTE, 0, vol, 0);
        SsUtKeyOnV(21, XA_CACHE_VAB, prog, 1, XA_CACHE_NOTE, 0, 0, vol);
        g_XaCacheT0 = VSync(-1);
        g_CdSoundCommandStep = 1;
        break;
    case 1:
        // the CD's audio off a frame on, when the cache sounds (its own copy
        // of the loop start plays until then), before the drive seeks (it
        // may play noise there)
        SsSetSerialAttr(SS_SERIAL_A, SS_MIX, SS_SOFF);
        // (no SeekL ahead of the read: the parked head drifts with the
        // disc's spin, the read's re-seek then took 5 to 13 frames; one
        // seek from the playing position takes the same time each loop)
        if (DoCdCommand(CdlSetloc, (u_char*)&D_8013B640, NULL) == 0) {
            g_CdSoundCommandStep++;
        }
        break;
    case 2: // the read's frame (the loop config's spare byte)
        if (VSync(-1) - g_XaCacheT0 >= c->unk22f) {
            g_CdSoundCommandStep++;
        }
        break;
    case 3:
        if (DoCdCommand(CdlReadN, NULL, NULL) == 0) {
            g_CdSoundCommandStep++;
        }
        break;
    case 4:
        if (DoCdCommand(CdlNop, NULL, g_CdCommandResult) == 0 &&
            !(g_CdCommandResult[0] & CdlStatSeek)) {
            g_CdSoundCommandStep++;
        }
        break;
    case 5: // the XA on: the cache fades out (its tones' release)
        SsSetSerialAttr(SS_SERIAL_A, SS_MIX, SS_SON);
        SsUtKeyOffV(20);
        SsUtKeyOffV(21);
        D_8013AEF4 = VSync(-1);
        D_8013AE90 = c->unk228 - MOD_XA_CACHE_FRAMES; // (see case 0)
        SetReverbDepth(g_ReverbDepth);
        g_PlayingXaBgmId = D_8013845C;
        /* fallthrough */
    default:
        D_801390A0 = g_CdSoundCommandStep = 0;
        AdvanceCdSoundCommandQueue();
        break;
    }
    return 1;
}
