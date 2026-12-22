// SPDX-License-Identifier: AGPL-3.0-or-later
#include <version.h>
#if TARGET == TARGET_PSP
#include "rtop.h"

#include "../e_stage_name_jp.h"
#else
// (rtop.h, not just stage.h: STAGE_IS_RTOP picks the inverted banner)
#include "rtop.h"
#include "../e_stage_name_us.h"
#endif
