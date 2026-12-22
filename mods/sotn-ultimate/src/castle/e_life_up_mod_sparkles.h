// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: included by src/st/e_life_up.h (EntityLifeUpSpawn, every
// boss's Max HP Up / relic reward light; at file scope, in place)
//
// The particle without the GTE pipelines
// (retail: RotMatrix, TransMatrix, Set*, RotTransPers for
// its centre, then an identity matrix, ScaleMatrix and
// RotTransPers4 for its corners: 192 particles a frame
// slowed the game down). The centre is (r, 0, 0) turned
// by Rx * Ry * Rz (its first column) at z + 0x200, seen
// at H = 0x200; the corners the centre +/- the scaled
// half-size seen again at H / z, as retail's second pass.
// Same picture: 93% of corners within 1 px of retail's,
// the rest within 4 (checked, 2026-12-09). From the SOTN
// Ultimate add-on (Gerardo, aquagon-drag/sotn-ultimate-v2,
// e614d5ea3 / 15f76b922)
//
// One particle's four corners from its rotation (prim->next x3, y3, tpage),
// its scale (x2, y2) and its distance r from the reward.
static void ModLifeUpCorners(Primitive* prim, Entity* self, s32 XY_var) {
    s32 cx = rcos(prim->next->x3);
    s32 sx = rsin(prim->next->x3);
    s32 cy = rcos(prim->next->y3);
    s32 sy = rsin(prim->next->y3);
    s32 cz = rcos(LOH(prim->next->tpage));
    s32 sz = rsin(LOH(prim->next->tpage));
    s32 syz = (sy * cz) >> 12;
    s32 px = (((cy * cz) >> 12) * XY_var) >> 12;
    s32 py = ((((cx * sz) >> 12) + ((sx * syz) >> 12)) * XY_var) >> 12;
    s32 pz = 0x200 + ((((sx * sz) >> 12) - ((cx * syz) >> 12)) * XY_var >> 12);
    s32 hx = (prim->next->x2 * 8) >> 12;
    s32 hy = (prim->next->y2 * 8) >> 12;
    s32 r, tx, ty;

    if (pz < 1) {
        pz = 1;
    }
    r = 0x2000000 / pz; // 0x200 / z in 16.16
    tx = (px * r) >> 16;
    ty = (py * r) >> 16;
    prim->x0 = prim->x2 = self->posX.i.hi + (((tx - hx) * r) >> 16);
    prim->x1 = prim->x3 = self->posX.i.hi + (((tx + hx) * r) >> 16);
    prim->y0 = prim->y1 = self->posY.i.hi + (((ty - hy) * r) >> 16);
    prim->y2 = prim->y3 = self->posY.i.hi + (((ty + hy) * r) >> 16);
}
