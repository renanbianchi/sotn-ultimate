// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: included by src/dra/sound.c (at file scope, in place)
// Saturn port: the Saturn-only music
// (mods/sotn-ultimate/tools/gen_saturn_music.py) has config ids past the retail
// table, whose size can't change (g_SfxScripts right after it sits at a fixed
// address)
#define MOD_XA_MUSIC_TABLE
#include "../../../../src/dra/mod_xa_music.h"
// PSP dub toggle: the retail table keeps the PS1 voices; the PSP English
// recordings are extra streams (mods/sotn-ultimate/tools/repack_xa.py --dub
// writes mod_psp_xa.h: a bit per voice id from MOD_PSP_XA_FIRST that has a PSP
// version, and per set bit, in order, the stream's sector - MOD_PSP_XA_BASE
// (bits 0-14), its length unk228 (15-24) and file (25-30); channel =
// sector % 16, volume / mode as the PS1 config). While MOD_PSP_DUB_ON(), a
// voice id with a PSP version plays it. The JP dub (MOD_JP_DUB_ON) the same
// way from g_ModDub.jp (SEL's copy of src/st/sel/mod_jp_xa.h), with 11 bits
// of length (its lines run to 25.3 s) and 6 of file (26-31), and a version
// of the PSP dub's new line MOD_VO_DID_YOU_NOT; ids without one play the
// PSP / PS1 line as before.
#include "../../../../src/dra/mod_psp_xa.h"
// the new configs' JP versions (psp_dub.py EXTRA order from
// MOD_VO_DID_YOU_NOT; 0 = the English take): in DRA, SEL has no room (the
// rest of the JP table is SEL's, copied into g_ModDub.jp). Not const: DRA's
// data pad has room, its code pad not (2026-11-30: the PSP ending theme's
// config)
#include "../../../../src/st/sel/mod_jp_xa.h"
static u32 g_ModJpXaExtra[] = MOD_JP_XA_EXTRA;
// the place of voice id bit k among the set bits, -1 when clear
static s32 ModXaIndex(const u8* bits, s32 k) {
    s32 n;

    if (k < 0 || k > MOD_PSP_XA_LAST - MOD_PSP_XA_FIRST ||
        !(bits[k >> 3] & (1 << (k & 7)))) {
        return -1;
    }
    n = 0;
    while (--k >= 0) {
        if (bits[k >> 3] & (1 << (k & 7))) {
            n++;
        }
    }
    return n;
}
static const XaMusicConfig* ModXaConfig(s32 i) {
    const XaMusicConfig* c;
    XaMusicConfig* r;
    s32 k, n, len;
    u32 e;

    c = i >= MOD_XA_RETAIL_CONFIGS
            ? &g_ModXaMusicConfigs[i - MOD_XA_RETAIL_CONFIGS]
            : &g_XaMusicConfigs[i];
#ifdef MU_MOD_NOCTURNE_EN
    // the fairy's song: the PSP's English recording
    // (mods/sotn-ultimate/tools/gen_saturn_music.py ONESHOTS) with the PSP
    // dub, and with the PS1 dub's Missing lines English (the PS1 has only
    // the Japanese one); the JP dub and Missing lines Japanese keep it
    if (i == MU_NOCTURNE - 0x300 && !(MOD_STATUS_FLAGS & MOD_FLAG_JP_DUB) &&
        !MOD_FILL_JP()) {
        return &g_ModXaMusicConfigs[MU_MOD_NOCTURNE_EN - 0x300 -
                                    MOD_XA_RETAIL_CONFIGS];
    }
#endif
    k = i - (MOD_PSP_XA_FIRST - 0x300);
    if (MOD_JP_DUB_ON() && g_ModDub.jp.magic == MOD_JP_MAGIC) {
        e = 0;
#ifdef MOD_VO_DID_YOU_NOT
        // the new configs (psp_dub.py EXTRA, from MOD_VO_DID_YOU_NOT)
        n = i - (MOD_VO_DID_YOU_NOT - 0x300);
        if ((u32)n < LEN(g_ModJpXaExtra)) {
            e = g_ModJpXaExtra[n];
        }
#endif
        n = ModXaIndex(g_ModDub.jp.xaBits, k);
        if (n >= 0) {
            e = g_ModDub.jp.xa[n];
        }
        if (e) {
            k = g_ModDub.jp.xaBase;
            len = 11;
            goto build;
        }
    }
    // the PS1 dub's Missing lines English: the lines the PS1 never recorded
    // (game_mod.h MOD_XA_FILL: the Saturn Maria fight's, the Pixie's and the
    // Nose Demon's) take the PSP English recordings; Japanese: the US
    // disc's own (the Japanese takes)
#if defined(MOD_PTBR)
    if (i >= MOD_XA_RETAIL_CONFIGS || !MOD_PSP_DUB_ON()) {
        return c;
    }
#else
    if (i >= MOD_XA_RETAIL_CONFIGS ||
        (!MOD_PSP_DUB_ON() &&
         ((MOD_ULT_FLAGS2 & MOD_ULT_FILL_JP) || !MOD_XA_FILL(i)))) {
        return c;
    }
#endif
    n = ModXaIndex(g_ModPspXaBits, k);
    if (n < 0) {
        return c;
    }
    e = g_ModPspXa[n];
    k = MOD_PSP_XA_BASE;
    len = 10;
build:
    r = (XaMusicConfig*)g_ModDub.cfg;
    *r = *c;
    k += e & 0x7FFF;
    r->cd_addr = k & ~15;
    r->filter_channel_id = k & 15;
    r->unk228 = (e >> 15) & ((1 << len) - 1);
    r->filter_file = e >> (15 + len);
    return r;
}
#define XA_CONFIG(i) (*ModXaConfig(i))
