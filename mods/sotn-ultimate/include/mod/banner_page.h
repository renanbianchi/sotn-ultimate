// SPDX-License-Identifier: AGPL-3.0-or-later
// SOTN Ultimate: where the area name banners' picture (128x128 4bpp) waits
// in VRAM. Retail's stage name page is tpage 17 (VRAM x 64, y 256), but the
// Necromancy Laboratory's Fire Demon draws itself in x 0-127, y 256-511
// (tpages 16-17, src/st/rnz0/e_fire_demon.c) to dissolve: a banner still
// up then had its picture spoiled (player report and VRAM dump, 2026-12-17).
// There its banners (the English one, src/st/e_stage_name_us.h with
// tools/inv_names.py, and the Japanese dub's, src/banners/jp_banner.c) use
// tpage 0x16 (VRAM x 384, y 256): no RNZ0, DRA, weapon, familiar or mod
// load or render writes there (audit 2026-12-17; RNZ0's own banks use
// x 256-351 and 448-511)
#define MOD_BANNER_TPAGE 17
#define MOD_BANNER_X 64
#define MOD_BANNER_RNZ0_TPAGE 0x16
#define MOD_BANNER_RNZ0_X 384
