#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# Saturn port mod: build the Skeleton Leader's boss stage overlay
# (mods/sotn-ultimate/src/garden/slb): the Underground Garden's room 2 as a
# stage of its own (mods/sotn-ultimate/tools/slb_assets.py).
#
# As the Garden (mods/sotn-ultimate/tools/build_gdn.sh): compiled the way
# tools/builds/gen.py compiles WRP, linked at 0x80180000 with WRP's link
# script layout, written as build/us/TE5.BIN. The boss stage takes the unused
# TE5 disc slot (make disk prefers build/us files); its tiles go to
# build/us/F_TE5.BIN. Stage id MOD_STAGE_SLB (STAGE_TE5), see
# mods/sotn-ultimate/include/game_mod.h.
set -euo pipefail
# Go and Rust live in the author's home; make sure they are on PATH
source ~/.profile
cd "$(dirname "$0")/../../.."
OUT=build/us/mod/slb
rm -rf "$OUT"; mkdir -p "$OUT"

.venv/bin/python mods/sotn-ultimate/tools/slb_assets.py
# slb_assets.py writes build/us/slb_assets.us.yaml: the stage's asset
# config plus its compressed sprite blocks
./sotn.sh build-assets build/us/slb_assets.us.yaml >/dev/null

# link script: WRP's, with the boss stage's objects (and no warp.c)
[ -f build/us/stwrp.ld ] || { echo "FAIL build/us/stwrp.ld missing (build WRP first)"; exit 1; }
sed -e 's#build/us/src/st/wrp/#build/us/mod/slb/#g' -e 's/stwrp/stslb/g' \
    -e '/warp\.c\.o/d' -e '/^ *warp_c = \.;/d' build/us/stwrp.ld > "$OUT/stslb.ld"

objs=$(grep -o 'build/us/mod/slb/[^()]*\.o' "$OUT/stslb.ld" | sort -u)
for o in $objs; do
    rel=${o#build/us/mod/slb/}
    src=mods/sotn-ultimate/src/garden/slb/${rel%.o}
    mkdir -p "$(dirname "$o")"
    # -Isrc/st/wrp: the shared stage headers (src/st/*.h) include "../x.h" from a
    # stage folder; WRP is the stage these are compiled like
    VERSION=us mipsel-linux-gnu-cpp -Imods/sotn-ultimate/src/garden/slb -Isrc/st/wrp -lang-c -Iinclude -Iinclude/psxsdk -undef \
        -Wall -fno-builtin -Dmips -D__GNUC__=2 -D__OPTIMIZE__ -D__mips__ -D__mips -Dpsx \
        -D__psx__ -D__psx -D_PSYQ -D__EXTENSIONS__ -D_MIPSEL -D_LANGUAGE_C -DLANGUAGE_C \
        -DNO_LOGS -DHACKS -DUSE_INCLUDE_ASM -D_internal_version_us -DSOTN_STR "$src" |
        tools/sotn_str/target/release/sotn_str process --sjis |
        bin/cc1-psx-26 -G0 -w -funsigned-char -fpeephole -ffunction-cse -fpcc-struct-return \
            -fcommon -fverbose-asm -msoft-float -g -quiet -mcpu=3000 -fgnu-linker -mgas \
            -gcoff -O2 |
        bin/cmaspsx 2.34 |
        mipsel-linux-gnu-as -Iinclude -march=r3000 -mtune=r3000 -no-pad-sections -O1 -G0 -o "$o"
done

# D_80097904 (the menu reloads the tile pages, st_update.c), currentMusicId,
# stopMusicFlag, RotTransPers: as the Garden; g_ModTeleports: DRA's teleport
# table (D_800A245C, wherever the mod's DRA has it: st_update.c writes 0x7E)
tp=$(grep -oE '0x[0-9a-f]+ +D_800A245C$' build/us/dra.map | awk '{print $1}')
[ -n "$tp" ] || { echo "FAIL D_800A245C not in build/us/dra.map"; exit 1; }
mipsel-linux-gnu-ld -nostdlib --no-check-sections -Map "$OUT/stslb.map" -T "$OUT/stslb.ld" \
    -T config/undefined_syms.us.txt -T build/us/config/undefined_funcs_auto.us.stwrp.txt \
    -T build/us/config/undefined_syms_auto.us.stwrp.txt \
    --defsym D_80097904=0x80097904 --defsym currentMusicId=0x80097910 \
    --defsym stopMusicFlag=0x80097928 --defsym RotTransPers=0x8001824C \
    --defsym g_ModTeleports=$tp \
    -o "$OUT/stslb.elf"
mipsel-linux-gnu-objcopy -O binary "$OUT/stslb.elf" build/us/TE5.BIN

# the overlay, BSS included, must end before CASTLE_MAP_PTR (0x801E0000)
end=$(grep -oE '0x[0-9a-f]+ +stslb_BSS_END' "$OUT/stslb.map" | awk '{print $1}')
if [ $((end)) -gt $((0x801E0000)) ]; then
    echo "FAIL slb overlay ends at $end, past 0x801E0000"; exit 1
fi
echo "slb: TE5.BIN $(stat -c %s build/us/TE5.BIN) bytes, ends at $end"
