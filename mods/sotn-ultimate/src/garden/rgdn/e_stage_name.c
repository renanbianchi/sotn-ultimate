// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rgdn.h"

// Saturn port: the Saturn's inverted stages have no area-name popup (no
// layout id 0x09 in RSTAGE15): ours, placed by the converter
// (EXTRA_ENTITIES), its banner and flag from mod_inv_names.h

#if VERSION == VER_US
#include "../../../../../src/st/e_stage_name_us.h"
#endif

#if TARGET == TARGET_PSP || VERSION == VER_BETA_HD
#include "../../../../../src/st/e_stage_name_jp.h"
#endif
