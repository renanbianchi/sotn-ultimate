// SPDX-License-Identifier: AGPL-3.0-or-later
#include "slb.h"

// Saturn port: the boss stage has no area-name popup (never placed)

#if VERSION == VER_US
#include "../../../../../src/st/e_stage_name_us.h"
#endif

#if TARGET == TARGET_PSP || VERSION == VER_BETA_HD
#include "../../../../../src/st/e_stage_name_jp.h"
#endif
