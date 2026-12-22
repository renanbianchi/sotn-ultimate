// SPDX-License-Identifier: AGPL-3.0-or-later
// Saturn port: room 2's garden scene (the Saturn's entity 0x11 "scene"
// variants: trees, hedges, gazebo), narrower than the plain 4/5 and pulled
// in (mods/sotn-ultimate/tools/gdn_assets.py SCENE_SQUEEZE), on every balance
// (until 2026-12-12 Classic had the plain 4/5 look). The
// decorations' animset holds both (Ultimate: frame + g_ModSceneDx[0]), the
// layout the Classic places, g_ModSceneDx[1 + n] variant n's shift to its
// Ultimate place (mod_bg_blocks.h, generated). Picked every frame, so a
// balance change from the pause menu shows as soon as it closes. The shift
// applied is kept in the entity's ext (EntityBackgroundBlock uses none).
// Included after ../../../../../src/st/e_room_bg.h; the stage's E_ID_11
// runs this.
extern s16 g_ModSceneDx[];

void EntityModSceneBlock(Entity* self) {
    s16* applied = (s16*)&self->ext;
    s32 dx;

    if (!self->step) {
        *applied = 0;
    }
    EntityBackgroundBlock(self);
    dx = g_ModSceneDx[1 + self->params];
    if (dx == 0x7FFF) {
        return; // (one look)
    }
    // (the narrow look on every balance since the room's own tiles are
    // narrowed on all of them, 2026-12-12; the Classic frames stay in
    // the animset, unused)
    self->animCurFrame = self->params + 1 + g_ModSceneDx[0];
    self->posX.i.hi += dx - *applied;
    *applied = dx;
}
