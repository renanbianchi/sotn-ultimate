// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate resident module (resident.c): the max-up effect (Alucard's
// EntityLevelUpAnimation, src/dra/7E4BC.c: the caption, the zoom, the
// level-up sound), Ultimate balance (2026-11-27 / 28):
// - Richter and the Marias get it for a Life Max Up ("Life max up": their
//   max HP does go up, 5D5BC.c func_800FE044) and a Heart Max Up, which
//   also fills their hearts ("Heart maxed": the caption row made from the
//   disc's own sheet by mods/sotn-ultimate/tools/gen_heart_maxed.py). No
//   time stop: Alucard's (g_unkGraphicsStruct.unk28 3, Engine_5) runs only
//   his own entities there, so theirs would never end.
// - Alucard's doesn't stop time, as theirs never does, unless Extra
//   settings' Item pause is on (game_mod.h MOD_ULT_ITEM_PAUSE_ON).
#include <game.h>
#include <sfx.h>
#include <items.h>
#include "heart_maxed.h" // g_ModHeartMaxed: the caption's columns 72..95

void EntityLevelUpAnimation(Entity* self); // 7E4BC.c
Entity* GetFreeEntityReverse(s16 start, s16 end);
void DestroyEntity(Entity* e);
extern s32 D_80137960; // 5D5BC.c: Life Max Up captions owed (+1 each; Alucard's
                       // CheckAndDoLevelUp takes 1 per caption; 0 at a game's
                       // start, func_800FDE00)
typedef struct {
    u16 palette;
    u16 v; // the caption's row in the sheet (tpage 0x1C, u 0x80..)
} ModCaption;
extern ModCaption D_800AE180[4]; // 7E4BC.c: Level up, Heart, Life, Item
int MoveImage(RECT* rect, int x, int y);
int LoadImage(RECT* rect, u_long* p);

// the sheet (ANIMSET_DRA(1), VRAM x 800, y 256): "Heart maxed" in its empty
// rows 0x60..0x77, a copy of the Heart row (0x18) with columns 72..95 new
#define CAP_HEART_V 0x18
#define CAP_MAXED_V 0x60
#define CAP_LEVEL 0
#define CAP_HEART 1 // EntityLevelUpAnimation params >> 8
#define CAP_LIFE 2

static s32 g_ModLifeSeen = -1;  // D_80137960 last frame (-1: not yet)
static u8 g_ModHeartPend = 0;   // a Heart Max Up's effect to show
static u8 g_ModHeartUp = 0;     // ... the limit went up: retail's caption
static u8 g_ModLifePend = 0;    // a Life Max Up's
static u8 g_ModLevelPend = 0;   // a level-up's (Ultimate levels)
static u8 g_ModSheetWait = 0;   // frames since a save / loading room
extern s32 g_ExpNext[];         // 5D5BC.c: Alucard's EXP table
extern s32 g_LevelHPIncrease[]; // 5D5BC.c: HP per level, by tens

// The heart limit of Richter and the Marias: Classic 99
// (retail); the Saturn Maria 999 (hers from the start, as on the Saturn);
// Ultimate 99, then up with every Heart Max Up taken, 999 with all 23
// (99 + 900 * taken / 23: about 39 each). Counted from their collected
// flags, so the order and a balance round trip don't matter: g_CastleFlags
// bits from CASTLE_COLLECTIBLES_100, each = its stage's
// HEART_DROP_CASTLE_FLAG + its PrizeDrops index (src/st/*/e_collect.c,
// d_prize_drops.c; the Caverns' second one: no4_mod_glaring_cloth.h)
static const u16 g_ModHeartFlags[] = {
    0x002, 0x009,        // NO0 Marble Gallery
    0x021,               // NO2 Olrox's Quarters
    0x030, 0x037,        // NO3 / NP3 Castle Entrance
    0x040, 0x069, 0x05D, // NO4 Underground Caverns (0x69: MOD_NO4_HEART2)
    0x08A,               // CAT Catacombs
    0x0D0,               // ARE Colosseum
    0x0EF, 0x0F0,        // TOP Castle Keep
    0x13C,               // RNO0 Black Marble Gallery
    0x158,               // RNO1 Reverse Outer Wall
    0x183,               // RNO2 Death Wing's Lair
    0x19B,               // RNO3 Reverse Entrance
    0x1BF,               // RNO4 Reverse Caverns
    0x202, 0x207,        // RCAT Floating Catacombs
    0x229,               // RDAI Anti-Chapel
    0x27D, 0x27F,        // RARE Reverse Colosseum
    0x2E2,               // RNZ1 Necromancy Laboratory
};
#define MOD_HEARTS_SATURN 999
#define MOD_HEARTS_CLASSIC 99
#define MOD_HEARTS_ALL 999

static s32 ModHeartLimit(void) {
    s32 i;
    s32 n;
    u16 b;

    // the Saturn Maria: 999 from the start on Classic (as on the Saturn);
    // on Ultimate she grows as the others do
    if (MOD_PS1_BALANCE()) {
        return g_PlayableCharacter == PLAYER_MARIA && !MOD_MARIA_PSP()
                   ? MOD_HEARTS_SATURN
                   : MOD_HEARTS_CLASSIC;
    }
    for (i = n = 0; i < LEN(g_ModHeartFlags); i++) {
        b = g_ModHeartFlags[i];
        n += (g_CastleFlags[CASTLE_COLLECTIBLES_100 + (b >> 3)] >> (b & 7)) & 1;
    }
    // + their level's (game_mod.h MOD_LEVEL_HEARTS)
    n = MOD_HEARTS_CLASSIC +
        (MOD_HEARTS_ALL - MOD_HEARTS_CLASSIC) * n / LEN(g_ModHeartFlags) +
        MOD_LEVEL_HEARTS * (g_Status.level - 1);
    return n > MOD_HEARTS_ALL ? MOD_HEARTS_ALL : n;
}

// the HP their levels gave (the header's: the Balance switch moves it)
s32 ModResLevelHp(void) {
    s32 i;
    s32 n = 0;

    for (i = 2; i <= g_Status.level; i++) {
        n += g_LevelHPIncrease[i / 10];
    }
    return n;
}

// the byte DRA reads (game_mod.h MOD_LEVEL_ON / MOD_LEVEL_FROZEN): every
// frame (resident.c) and on every switch, before MakeAll reads it
// the flags DRA last worked the stats out with in play (make_all: their
// level's STR/CON/INT/LCK, ATT, DEF); 0xFF: not since play began
// (.data, no BSS: never 0 as it starts)
static u8 g_ModLevelMade = 0xFF;

void ModLevelSync(void) {
    u32 f = 0;

    if (g_PlayableCharacter != PLAYER_ALUCARD) {
        f = !MOD_PS1_BALANCE() && g_StageId != STAGE_ST0 &&
                    !(MOD_ULT_FLAGS2 & MOD_ULT_LEVELS_OFF)
                ? 1
                : 2;
    }
    MOD_RES->levelFlags = f;
    // a save's load works the stats out before play, with the title's
    // flags (theirs not yet set): a level's DEF and stats were lost until
    // something worked them out again (equipment, a level up; player report
    // 2026-12-05). In play, again whenever the flags differ from those
    if (g_GameState != Game_Play && g_GameState != Game_MainMenu) {
        g_ModLevelMade = 0xFF;
    } else if (g_GameState == Game_Play && g_GameStep == Play_Default &&
               g_ModLevelMade != f) {
        g_ModLevelMade = f;
        g_api.MakeAll();
    }
}

// the pause menu's Balance switch (src/pause_menu/charmenu.c PopBalance): the
// HP the levels gave moves with it unless Levels is off (gone already)
s32 ModResBalance(void) {
    ModLevelSync();
    ModResHearts();
    g_api.MakeAll();
    return MOD_ULT_FLAGS2 & MOD_ULT_LEVELS_OFF ? 0 : ModResLevelHp();
}

// Extra settings' Levels row (charmenu.c; Ultimate only): off takes the
// level's HP, hearts, stats and DEF away, on gives them back (the level and
// EXP stay), as the Balance switch does
void ModResLevels(void) {
    s32 n = ModResLevelHp();

    MOD_ULT_FLAGS2 ^= MOD_ULT_LEVELS_OFF;
    ModLevelSync();
    if (MOD_ULT_FLAGS2 & MOD_ULT_LEVELS_OFF) {
        if (g_Status.hpMax > n) {
            g_Status.hpMax -= n;
        }
        g_Status.hp -= n;
        if (g_Status.hp < 1) {
            g_Status.hp = 1;
        }
        if (g_Status.hp > g_Status.hpMax) {
            g_Status.hp = g_Status.hpMax;
        }
    } else {
        g_Status.hpMax += n;
        g_Status.hp += n;
    }
    ModResHearts();
    g_api.MakeAll();
}

// their status screen (charmenu.c CmStats): the ATT value (no weapons: a
// fixed one, Richter's doubled by the poison) with their level's bonus, and
// on Ultimate LEVEL / EXP / NEXT where Alucard's are (menu.c)
void MenuDrawStr(const char* str, s32 x, s32 y, MenuContext* ctx);
void MenuDrawInt(s32 number, s32 x, s32 y, MenuContext* ctx);
extern const char* g_MenuStr[];
// a button's glyph(s) on the status screen, as Alucard's hands (DRA
// MenuDrawStats): their own button set-up's button for action f (game_mod.h
// MOD_PAD_WORD: 0 the attack, 1 the kick)
extern u8 g_ChButtons[];
extern u8 g_ChButtons2[];
void MenuDrawChar(s32 ch, s32 x, s32 y, MenuContext* ctx);

static void StatButton(s32 f, s32 y, MenuContext* ctx) {
    s32 b = ((MOD_PAD_WORD(MOD_PAD_CHAR()) >> (f * 3)) & 7) ^ f;

    if (b < 4) {
        MenuDrawChar(g_ChButtons[b], 248 + 44, y, ctx);
    } else {
        MenuDrawChar(g_ChButtons[b], 248 + 40, y, ctx);
        MenuDrawChar(g_ChButtons2[b - 4], 248 + 48, y, ctx);
    }
}

void ModResStats(MenuContext* ctx) {
    s32 a, k, a2;

    // the kick's damage too, on a second line as Alucard's two hands
    // (2026-12-06): Richter's Spin Kick on Ultimate (its Blade Dash hit, src/ric
    // PL_W_BIBLE_BEAM 80), the Saturn Maria's kicks (mar_attacks.h 30)
    k = 0;
    if (g_PlayableCharacter == PLAYER_RICHTER) {
        a = g_Player.timers[ALU_T_POISON] ? 64 : 32;
        if (!MOD_PS1_BALANCE()) {
            k = 80;
        }
    } else {
        a = MOD_MARIA_PSP() ? 12 : 15;
        if (!MOD_MARIA_PSP()) {
            k = 30;
        }
    }
    if (MOD_LEVEL_ON()) {
        a += a * MOD_LEVEL_DMG_PCT * (g_Status.level - 1) / 100;
        k += k * MOD_LEVEL_DMG_PCT * (g_Status.level - 1) / 100;
        MenuDrawStr(g_MenuStr[8], 248, 40, ctx);
        MenuDrawInt(g_Status.level, 304, 40, ctx);
        MenuDrawStr(g_MenuStr[5], 32, 176, ctx);
        MenuDrawInt(g_Status.exp, 144, 176, ctx);
        MenuDrawStr(g_MenuStr[6], 32, 188, ctx);
        MenuDrawInt(g_Status.level != 99
                        ? g_ExpNext[g_Status.level + 1] - g_Status.exp
                        : 0,
                    144, 188, ctx);
    }
    // the attack's button beside it with one line too (the PSP Maria's
    // Square, Richter's whip on PS1 balance; 2026-12-15)
    a2 = k ? 88 : 93;
    StatButton(0, a2, ctx);
    MenuDrawInt(a, 248 + 76, a2, ctx);
    if (k) {
        StatButton(1, 98, ctx);
        MenuDrawInt(k, 248 + 76, 98, ctx);
    }
}

// Ultimate levels (game_mod.h MOD_LEVEL_*; only Alucard's player calls
// DRA's CheckAndDoLevelUp): HP as his, the heart limit, the stats and DEF
// (MakeAll), and his "Level up" effect
void ModResHearts(void);
static void ModLevelUp(void) {
    s32 n;

    if (g_Status.level >= 99 || g_ExpNext[g_Status.level + 1] > g_Status.exp) {
        return;
    }
    do {
        g_Status.level++;
        n = g_LevelHPIncrease[g_Status.level / 10];
        g_Status.hpMax += n;
        g_Status.hp += n;
    } while (
        g_Status.level < 99 && g_ExpNext[g_Status.level + 1] <= g_Status.exp);
    ModResHearts();
    g_api.MakeAll();
    g_ModLevelPend = 1;
}

// the header's: the pause menu's Balance switch and Maria's version change
// (src/pause_menu/charmenu.c PopBalance, menu_mod_charmenu.h ModMariaConvert)
void ModResHearts(void) {
    if (g_PlayableCharacter == PLAYER_ALUCARD) {
        return;
    }
    g_Status.heartsMax = ModHeartLimit();
    if (g_Status.hearts > g_Status.heartsMax) {
        g_Status.hearts = g_Status.heartsMax;
    }
}

// a Heart Vessel taken by Richter or a Marias (from inv_music.c's
// g_api.PlaySfx wrapper: the stage's CollectHeartVessel plays the pickup
// sound with the prize as g_CurrentEntity, then adds its 30 hearts, capped)
void ModVesselSfx(s32 id) {
    if (id == SFX_HEART_PICKUP && g_PlayableCharacter != PLAYER_ALUCARD &&
        !MOD_PS1_BALANCE() &&
        g_CurrentEntity >= &g_Entities[STAGE_ENTITY_START] &&
        (g_CurrentEntity->params & 0x7FFF) == ITEMDROP_HEART_VESSEL) {
        // the limit up (this one's collected flag is set already: the
        // stage's EntityPersistentItemDrop sets it before the pickup runs);
        // at the limit (the Saturn Maria's 999): "Heart maxed"
        s32 lim = ModHeartLimit();

        g_ModHeartUp = g_Status.heartsMax < lim;
        if (g_ModHeartUp) {
            g_Status.heartsMax = lim;
        }
        g_Status.hearts = g_Status.heartsMax;
        g_ModHeartPend = 1;
    }
}

// the effect's update: DRA's, without the factory children it makes
// (BP_BLINK_WHITE, BP_RIPPLE_OUTLINE: DRA blueprints, which Richter's and
// Maria's factories would read as theirs) and without the time stop
static void ModVesselFx(Entity* self) {
    Entity* e;

    EntityLevelUpAnimation(self);
    for (e = &g_Entities[8]; e < &g_Entities[16]; e++) {
        if (e->entityId == 1 && !e->step && e->ext.factory.parent == self) {
            DestroyEntity(e); // (1: E_FACTORY)
        }
    }
    if (g_unkGraphicsStruct.unk28 == 3) {
        g_unkGraphicsStruct.unk28 = 0;
    }
}

static s32 ModVesselSpawn(s32 cap) {
    Entity* e = GetFreeEntityReverse(0x30, 0x40);
    RECT r;

    if (!e) {
        return 0;
    }
    if (cap == CAP_HEART) {
        // (the sheet is loaded again at a game load, a save / load room's
        // exit and a costume swap: the row is made each time)
        r.x = 800;
        r.y = 256 + CAP_HEART_V;
        r.w = 32;
        r.h = 24;
        MoveImage(&r, 800, 256 + CAP_MAXED_V);
        r.x = 800 + 72 / 4;
        r.y = 256 + CAP_MAXED_V;
        r.w = 6;
        LoadImage(&r, (u_long*)g_ModHeartMaxed);
        // (the limit up: retail's "Heart max up"; at the limit: ours)
        D_800AE180[CAP_HEART].v = g_ModHeartUp ? CAP_HEART_V : CAP_MAXED_V;
    }
    DestroyEntity(e);
    // the id only marks the slot used: the player loop reads its own
    // function table only for an entity at step 0, and the first update
    // below moves it on
    e->entityId = 0xFE;
    e->params = cap << 8;
    e->pfnUpdate = ModVesselFx;
    ModVesselFx(e);
    if (!e->step) {
        DestroyEntity(e); // (no primitives free: tried again next frame)
        return 0;
    }
    return 1;
}

// the title screen (pad.c ModPadRead, every state) drops captions still
// waiting: a level-up waiting in a save room, the game left for the title
// there, showed in a new game on the prologue horse. Not
// at a game start: a save's load finds its level-ups as it loads, and their
// caption waits for the save room's exit. The Life Max Up count seen is
// forgotten too (the next game's starts again from its own)
void ModVesselDrop(void) {
    g_ModLifePend = g_ModHeartPend = g_ModLevelPend = 0;
    g_ModSheetWait = 0;
    g_ModLifeSeen = -1;
}

void ModVessel(void) {
    Entity* e;
    s32 n;

    if (g_PlayableCharacter == PLAYER_ALUCARD) {
        D_800AE180[CAP_HEART].v = CAP_HEART_V;
        // Ultimate Alucard: his caption effect without its time stop unless
        // Item pause is on (Summon Spirit's stop, the other unk28 3, stays)
        if (g_unkGraphicsStruct.unk28 == 3 && MOD_ALU_ULTIMATE() &&
            !(MOD_ULT_FLAGS2 & MOD_ULT_ITEM_PAUSE_ON)) {
            for (e = &g_Entities[4]; e < &g_Entities[64]; e++) {
                if (e->pfnUpdate == EntityLevelUpAnimation) {
                    g_unkGraphicsStruct.unk28 = 0;
                    break;
                }
            }
        }
        g_ModLifeSeen = -1;
        return;
    }
    // (only a rise: the count drops to 0 as a game starts, which read as a
    // Life Max Up and showed its caption in a new game's prologue, tester
    // report 2026-12-21)
    if (g_ModLifeSeen >= 0 && D_80137960 > g_ModLifeSeen) {
        g_ModLifePend = 1;
    }
    g_ModLifeSeen = D_80137960;
    // the Saturn Maria's base is 200 HP (her MarFxInit, both balances):
    // never below it plus her levels' (an older save had less;
    // 2026-12-01). Life Max Ups add on top
    // (in play only: a version switch from the menu converts her HP on
    // the way out, src/pause_menu/menu_mod_charmenu.h ModMariaConvert)
    if (g_PlayableCharacter == PLAYER_MARIA && !MOD_MARIA_PSP() &&
        g_GameEngineStep == Engine_Normal) {
        n = 200 + (MOD_LEVEL_ON() ? ModResLevelHp() : 0);
        if (g_Status.hpMax < n) {
            g_Status.hp += n - g_Status.hpMax;
            g_Status.hpMax = n;
        }
        // her heart limit on Ultimate: her init (MarFxInit) and older saves
        // set 999; the Heart Max Ups' instead (ModHeartLimit)
        if (!MOD_PS1_BALANCE()) {
            ModResHearts();
        }
    }
    if (MOD_PS1_BALANCE()) {
        g_ModLifePend = g_ModHeartPend = g_ModLevelPend = 0; // (Classic)
        return;
    }
    if (MOD_LEVEL_ON()) {
        ModLevelUp();
    } else {
        g_ModLevelPend = 0; // (Levels off: a waiting caption goes too)
    }
    // (each effect its own entity, started at once: two upgrades taken
    // together play together, as Alucard's do; they waited for each other
    // before, player report 2026-12-11)
    if (g_GameStep != Play_Default || g_GameEngineStep != Engine_Normal ||
        g_unkGraphicsStruct.unk28) {
        return;
    }
    // not in a save / loading room, nor until 30 frames after one: their
    // objects take the captions' sheet's VRAM (x 800, y 256), which DRA
    // loads again on the way out (5087C.c, the room flags 0x20 / 0x40). A
    // save loaded with enough EXP levels up there
    if (D_8003C708.flags & (FLAG_UNK_40 | FLAG_UNK_20)) {
        g_ModSheetWait = 30;
        return;
    }
    if (g_ModSheetWait) {
        g_ModSheetWait--;
        return;
    }
    if (g_ModHeartPend) {
        g_ModHeartPend = !ModVesselSpawn(CAP_HEART);
    }
    if (g_ModLifePend) {
        g_ModLifePend = !ModVesselSpawn(CAP_LIFE);
    }
    if (g_ModLevelPend) {
        g_ModLevelPend = !ModVesselSpawn(CAP_LEVEL);
    }
}
