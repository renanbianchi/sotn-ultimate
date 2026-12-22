// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rbo7.h"
// SOTN Ultimate: the area's track as the stage table holds it (the
// Music order option, mods/sotn-ultimate/src/audio/inv_music.c)
#if defined(MOD_ULTIMATE)
#define MOD_AREA_MUSIC MOD_STAGE_MUSIC(STAGE_RNO2)
#else
#define MOD_AREA_MUSIC MU_FINAL_TOCATTA
#endif

extern EInit g_EInitInteractable;
extern s32 D_us_80180564;

s32 g_BossMgrState = BOSS_MGR_IDLE;

void EntityBossFightManager(Entity* self) {
    Entity* entity;
    s32 x;
    s32 y;

    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitInteractable);
        /* fall through */
    case 1:
        entity = &PLAYER;
        x = entity->posX.i.hi + g_Tilemap.scrollX.i.hi;
        if (x > 0x80 && x < 0x180) {
            D_us_80180564 = 1;
            g_BossMgrState = BOSS_MGR_FIGHT_ON;
            g_api.TimeAttackController(
                TIMEATTACK_EVENT_AKMODAN_II_DEFEAT, TIMEATTACK_SET_VISITED);
            stopMusicFlag = true;
            currentMusicId = MU_FESTIVAL_OF_SERVANTS;
            self->step++;
        }
        break;

    case 2:
        if (g_api.func_80131F68() == false) {
            stopMusicFlag = false;
            g_api.PlaySfx(currentMusicId);
            self->step++;
        }
        break;

    case 3:
        if (g_BossMgrState & BOSS_MGR_DEFEAT) {
            g_api.TimeAttackController(
                TIMEATTACK_EVENT_AKMODAN_II_DEFEAT, TIMEATTACK_SET_RECORD);
            g_api.PlaySfx(SET_UNK_90);
            currentMusicId = MOD_AREA_MUSIC;
            self->step++;
        }
        break;

    case 4:
        if (g_BossMgrState & BOSS_MGR_TERMINATED) {
            self->step++;
        }
        break;

    case 5:
        x = 0x100 - g_Tilemap.scrollX.i.hi;
        y = 0x180 - g_Tilemap.scrollY.i.hi;
        entity = AllocEntity(&g_Entities[0xA0], &g_Entities[0xC0]);
        if (entity == NULL) {
            break;
        }
        CreateEntityFromEntity(E_ID(LIFE_UP_SPAWN), self, entity);
        entity->posX.i.hi = x;
        entity->posY.i.hi = y;
        entity->params = 0x13;
        D_us_80180564 = 0;
        stopMusicFlag = true;
        currentMusicId = MOD_AREA_MUSIC;
        self->step++;
        break;

    case 6:
        if (g_api.func_80131F68() == false) {
            stopMusicFlag = false;
            g_api.PlaySfx(currentMusicId);
            self->step++;
        }
        break;
    }
}
