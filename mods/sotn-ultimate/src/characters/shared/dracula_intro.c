// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module: Richter's and the Marias' pose in Dracula's
// intro.
#include <game.h>

// Richter / the Marias at Dracula (Ultimate; RCEN lets them on): RBO6's
// intro (EntityUnkID28, src/boss/rbo6/e_cutscene_faders.c) holds the player
// on Alucard's kneeling frame 0xBF while the room is dark: another of their
// frames, or past their sheet. RBO6's code can't change
// (its layout bug: Dracula's triangles), so while it does, entry 0xBF of
// their frame table (g_api.o.spriteBanks[0x10], what DRA's renderer reads
// for animSet 0x8010, 4B758.c; in RAM) points at a waiting pose:
// Richter's relaxed stand (7, the pose of his ending: the author's pick), the
// Saturn Maria's current pose (382 frames; only the current one's image is
// decoded, so it must be the pose her animation is on). The PSP Maria's table
// has 124 (maria_spr): past its end, so hers is swapped whole for a copy here
// with an entry 0xBF (her current pose). Both put back once the intro lets go
#define KNEEL_FRAME 0xBF
// his relaxed stand (ric_anim_stand_relax), as in his ending
#define RIC_WAIT_FRAME 7
static s16* g_ModKneelOrig = NULL;
static s16** g_ModKneelTable = NULL;
#define MAR2_FRAMES 124             // src/maria/gen/maria_spr.h maria_spr[]
static s16** g_ModKneelBank = NULL; // the PSP Maria's own table
static s16* g_ModKneelCopy[KNEEL_FRAME + 1] = {(s16*)1}; // (.data, no BSS)
// the frame the player's own animation is on (the Saturn Maria decodes only
// that one's image, MarDecodeSprites: any other of her frames is a blank):
// its current pose, or the one before when that is a control entry
static s32 ModKneelPose(void) {
    AnimationFrame* a = &PLAYER.anim[PLAYER.pose];

    if ((u16)(a->duration + 3) < 4 && PLAYER.pose) { // -3..0: control
        a--;
    }
    return a->pose & 0x1FF;
}

void ModRbo6Kneel(void) {
    if (g_StageId == STAGE_RBO6 && g_PlayableCharacter != PLAYER_ALUCARD &&
        PLAYER.animCurFrame == KNEEL_FRAME && g_Player.demo_timer) {
        if (g_PlayableCharacter == PLAYER_MARIA && MOD_MARIA_PSP()) {
            s16*** banks = (s16***)g_api.o.spriteBanks;
            s32 i;

            if (!g_ModKneelBank) {
                g_ModKneelBank = banks[0x10];
                for (i = 0; i < KNEEL_FRAME; i++) {
                    g_ModKneelCopy[i] =
                        i < MAR2_FRAMES ? g_ModKneelBank[i] : NULL;
                }
                banks[0x10] = g_ModKneelCopy;
            }
            g_ModKneelCopy[KNEEL_FRAME] = g_ModKneelBank[ModKneelPose()];
            return;
        }
        if (!g_ModKneelTable) {
            g_ModKneelTable = ((s16***)g_api.o.spriteBanks)[0x10];
            g_ModKneelOrig = g_ModKneelTable[KNEEL_FRAME];
        }
        g_ModKneelTable[KNEEL_FRAME] =
            g_ModKneelTable[g_PlayableCharacter == PLAYER_RICHTER
                                ? RIC_WAIT_FRAME
                                : ModKneelPose()];
        return;
    }
    if (g_ModKneelTable) {
        g_ModKneelTable[KNEEL_FRAME] = g_ModKneelOrig;
        g_ModKneelTable = NULL;
    }
    if (g_ModKneelBank) {
        ((s16***)g_api.o.spriteBanks)[0x10] = g_ModKneelBank;
        g_ModKneelBank = NULL;
    }
}
