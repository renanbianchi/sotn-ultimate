// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: included by src/st/top/cutscene.c (at file scope, in place)
// The PSP's Castle Keep talks after the rescue, on Alucard's Ultimate
// balance (player request, 2026-11-30; the PSP: src/st/top/cutscene.c and
// post_richter_cutscene.c TARGET_PSP). With the inverted castle open,
// entering the Keep spawns Richter and Maria where the rescue scene left
// them and a talk spot (Up near them); the talks alternate, Richter's
// first (castle flag TOP_FIGHT_CS_UNK1), and Richter's sets
// TOP_FIGHT_CS_UNK2, which Shaft's scene reads (src/st/rcen/cutscene.c: his
// "So you are the one called Shaft?" opening). They stay until two of the
// PSP's five bosses below are beaten. Voices: PS1 slots 0x3FC (Richter)
// and 0x3FD (Maria), unused on the US disc
#if defined(MOD_ULTIMATE) && VERSION == VER_US
// (read-only data: TOP's .data must stay retail, its PSP / JP / PT-BR
// script copies are mapped by retail address)
#define MOD_KEEP_RO __attribute__((section(".rodata")))
#include "top_mod_keep_talk_data.h"
// the PSP's three entities (post_richter_cutscene.c): spawned here with
// their functions set directly, as the PSP's talk_script events spawn them
// (disks/psp/PSPBIN/top.bin: slots 0x89-0x8B, ids 0x2C-0x2E at these
// positions) -- not through EntityUpdates, whose table (TOP's .data) must
// stay retail
void func_pspeu_09249898(Entity* self); // the talk spot (Up near them)
void func_pspeu_092496C8(Entity* self); // Richter
void func_pspeu_092497B0(Entity* self); // Maria
static s32 g_ModKeepTalking;            // the cutscene entity runs the talks

static void ModKeepSpawn(s32 slot, s32 id, PfnEntityUpdate f, s32 x, s32 y) {
    Entity* e = &g_Entities[slot] + STAGE_ENTITY_START;

    DestroyEntity(e);
    e->entityId = id;
    e->pfnUpdate = f;
    e->posX.i.hi = x - g_Tilemap.scrollX.i.hi;
    e->posY.i.hi = y - g_Tilemap.scrollY.i.hi;
}

static void ModKeepTalkSpawn(void) {
    ModKeepSpawn(0x89, 0x2C, func_pspeu_09249898, 0x348, 0x380);
    ModKeepSpawn(0x8A, 0x2D, func_pspeu_092496C8, 0x340, 0x3B7);
    ModKeepSpawn(0x8B, 0x2E, func_pspeu_092497B0, 0x350, 0x3B7);
}

static s32 ModKeepTalkOn(void) {
    s32 n = 0;

    if (!MOD_ALU_ULTIMATE()) {
        return 0;
    }
    n += g_api.TimeAttackController(
             TIMEATTACK_EVENT_DARKWING_BAT_DEFEAT, TIMEATTACK_GET_RECORD) != 0;
    n += g_api.TimeAttackController(
             TIMEATTACK_EVENT_AKMODAN_II_DEFEAT, TIMEATTACK_GET_RECORD) != 0;
    n += g_api.TimeAttackController(
             TIMEATTACK_EVENT_MEDUSA_DEFEAT, TIMEATTACK_GET_RECORD) != 0;
    n += g_api.TimeAttackController(
             TIMEATTACK_EVENT_THE_CREATURE_DEFEAT, TIMEATTACK_GET_RECORD) != 0;
    n += g_api.TimeAttackController(
             TIMEATTACK_EVENT_DEATH_DEFEAT, TIMEATTACK_GET_RECORD) != 0;
    return n < 2;
}
#endif
