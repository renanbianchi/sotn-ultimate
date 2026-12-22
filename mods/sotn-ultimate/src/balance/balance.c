// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): the Balance row (Player
// Select, Extra settings; game_mod.h MOD_FLAG_PS1_BALANCE, and Alucard's
// Ultimate, which plays with the Saturn's values).
// g_EquipDefs / g_EnemyDefs keep the PS1 values; this writes either the PS1
// or the Saturn value of each field the Saturn changed, every frame of play,
// so a new game, a loaded save and a live flag change all take effect (DRA
// is loaded once, never reloaded; stages read these tables through g_api).
#include <game.h>

// DRA (src/dra/dra.h)
extern EnemyDef g_EnemyDefs[];
extern Equipment g_EquipDefs[];

typedef struct {
    u16 off; // byte offset in the table
    u8 size;
    u8 enemy; // 1 g_EnemyDefs, 2 the bare-hand hitboxes, else g_EquipDefs
    u32 ps1;
    u32 sat;
} ModBalanceField;
#define MOD_BAL_FIELD(T, i, f, enemy, a, b)                                    \
    { (i) * sizeof(T) + (u32) & ((T*)0)->f, sizeof(((T*)0)->f), enemy, a, b }
#define MOD_BAL_EQ(i, f, a, b) MOD_BAL_FIELD(Equipment, i, f, 0, a, b)
#define MOD_BAL_EN(i, f, a, b) MOD_BAL_FIELD(EnemyDef, i, f, 1, a, b)
// the bare-hand punches' hitboxes (D_800B0188, FrameProperty x of each
// punch's hitting frame): the Saturn's reach further (ALUCARD.PRG
// 0x060B24B0, already in PS1 units; the Knuckles slot, src/weapon/w_001.c,
// follows the same)
#define MOD_BAL_BARE(hb, a, b)                                                 \
    { (hb) * 4, 1, 2, a, b }
extern s8 D_800B0188[];
#if defined(MOD_OUTER_WALL_GHOST)
static const char g_ModGhostName[] = _S("Ghost Skull");
#endif
static const ModBalanceField g_ModBalance[] = {
#include "../../../../src/dra/gen/us/mod_balance.h"
    MOD_BAL_BARE(4, 18, 23),
    MOD_BAL_BARE(6, 12, 17),
    MOD_BAL_BARE(8, 18, 28),
    MOD_BAL_BARE(10, 19, 30),
    MOD_BAL_BARE(11, 21, 30),
#if defined(MOD_OUTER_WALL_GHOST)
// its name too (retail leaves it empty: the Faerie Scroll and the Library
// show it; here, not in SEL's fixed text, which has no room)
#define MOD_BAL_GHOST_NAME                                                     \
    { 0xB1 * sizeof(EnemyDef), 4, 1, (u32)g_ModGhostName, (u32)g_ModGhostName }
// the Ghost Skull (record 0xB1, the cut Outer Wall skull's only: retail's
// placeholder 1 HP / level 1): a mid-Outer Wall flaming skull
// (2026-11-30), the same on every balance (it only appears on Ultimate)
#define MOD_BAL_GHOST(f, v) MOD_BAL_EN(0xB1, f, v, v)
    MOD_BAL_GHOST(hitPoints, 30),
    MOD_BAL_GHOST(attack, 18),
    MOD_BAL_GHOST(defense, 0),
    MOD_BAL_GHOST(level, 14),
    MOD_BAL_GHOST(exp, 90),
    MOD_BAL_GHOST(weaknesses, ELEMENT_HOLY | ELEMENT_ICE),
    MOD_BAL_GHOST(strengths, 0),
    MOD_BAL_GHOST(immunes, ELEMENT_POISON | ELEMENT_STONE),
    MOD_BAL_GHOST(absorbs, ELEMENT_FIRE),
    MOD_BAL_GHOST_NAME,
#endif
};

void CheckWeaponCombo(void);

void ModApplyBalance(void) {
    const ModBalanceField* p;
    u8* d;
    u32 v;
    s32 changed = 0;

    for (p = g_ModBalance; p < &g_ModBalance[LEN(g_ModBalance)]; p++) {
        d = (p->enemy == 2 ? (u8*)D_800B0188
             : p->enemy    ? (u8*)g_EnemyDefs
                           : (u8*)g_EquipDefs) +
            p->off;
        // (the equipment and the bare hands: the weapons' balance, the
        // Ultimate's Weapons row; the enemies: the Balance row)
        v = (p->enemy == 1 ? MOD_PS1_BALANCE() : MOD_PS1_WEAPONS())
                ? p->ps1
                : p->sat;
        if (p->size == 4) {
            changed |= *(u32*)d != v;
            *(u32*)d = v;
        } else if (p->size == 2) {
            changed |= *(u16*)d != (u16)v;
            *(u16*)d = v;
        } else {
            changed |= *d != (u8)v;
            *d = v;
        }
    }
    // the two-hand combo (Mablung + Woodland Shield) is cached when the
    // equipment changes; redo it when the balance swaps the tables under it
    // (a save of the other balance loaded without a reboot, a live flag poke)
    if (changed) {
        CheckWeaponCombo();
    }
}
