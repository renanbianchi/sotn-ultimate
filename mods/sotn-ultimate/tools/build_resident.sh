#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate: the resident module (the files listed below, each in its
# feature's folder under mods/sotn-ultimate/src/; resident/resident.c first)
# -> build/us/ULTIMATE.BIN (BIN/ULTIMATE.BIN, a new file after the mod's
# other BIN files in config/disk.us.lba), MOD_RES_LEN bytes, linked at
# MOD_RES_ADDR (the RAM between main.exe's BSS and DRA) against the built
# DRA's symbols. DRA reads it once at boot (src/resident/
# 42398_mod_resident_load.h) and calls its frame entry in play.
# Run after DRA's link (build_disc.sh checks the addresses again after make
# disk relinks it). Size failures exit 3 (build_disc.sh's pre-check).
set -euo pipefail
cd "$(dirname "$0")/../../.."
OUT=build/us/mod/resident
SRC=mods/sotn-ultimate/src
mkdir -p "$OUT"
G="mods/sotn-ultimate/include/game_mod.h mods/sotn-ultimate/include/mod/*.h" # (game_mod.h and its parts: $G unquoted below)
ADDR=$(grep -hoE "#define MOD_RES_ADDR 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
MAGIC=$(grep -hoE "#define MOD_RES_MAGIC 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
LEN=$(grep -hoE "#define MOD_RES_LEN 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
# the high part (game_mod.h MOD_RES_HI_ADDR = MOD_LANG_AREA + its length)
LANG=$(grep -hoE "#define MOD_LANG_AREA 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
LANG_LEN=$(grep -hoE "#define MOD_LANG_AREA_LEN 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
HI_ADDR=$(printf "0x%X" $((LANG + LANG_LEN)))
HI_LEN=$(grep -hoE "#define MOD_RES_HI_LEN 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
HI_MAX=$(grep -hoE "#define MOD_RES_HI_MAX 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
HI_MAGIC=$(grep -hoE "#define MOD_RES_HI_MAGIC 0x[0-9A-Fa-f]+" $G | awk '{print $3}')
# the files linked into the high part (the rest: the low part). Situational
# code first (the staff roll's additions run only at the ending), then the
# biggest growing systems (the minimap and the map's extras, the rumble tables)
# (the staff roll's code itself is no longer here: src/credits/credits_roll.c,
# read with its text; hud_hearts moved up for the Bestiary row's
# room in the low part, 2026-12-11)
# (cd_borrow: the JP banner loader's only 2026-12-20; movie_pad:
# SEL's movies only, 2026-12-21)
HI="credits minimap rumble fullscreen subtitles hud_hearts jp_banner_load cd_borrow enemy_names char_banks movie_pad"

objs=()
# MOD_RES_DEFS: extra -D flags (for a test build)
# each file in its feature's folder (mods/sotn-ultimate/src/<feature>/), in
# the link order; its object keeps the file's name
for f in resident/resident characters/shared/dracula_intro screen/screen_default demo/demo items/hand_order balance/balance minimap/minimap balance/jewel input/pad input/rumble characters/richter/ric_moves audio/sound_tracks audio/xa_loop audio/inv_music audio/cd_borrow progression/vessel credits/credits audio/jp_sfx hud/hud_hearts screen/fullscreen pause_menu/exit main_menu/filecentre pause_menu/options pause_menu/dub_text subtitles/subtitles_scan subtitles/subtitles banners/jp_banner_load enemies/enemy_names characters/shared/char_banks input/movie_pad; do # (resident first: its header)
    c=$(basename $f) # (resident first: its header)
    VERSION=us mipsel-linux-gnu-cpp -Iinclude -Iinclude/psxsdk -Isrc/dra -I"$OUT" -lang-c \
        -undef -Wall -fno-builtin -Dmips -D__GNUC__=2 -D__OPTIMIZE__ -D__mips__ -D__mips \
        -Dpsx -D__psx__ -D__psx -D_PSYQ -D__EXTENSIONS__ -D_MIPSEL -D_LANGUAGE_C \
        -DLANGUAGE_C -DNO_LOGS -DHACKS -DUSE_INCLUDE_ASM -D_internal_version_us -DSOTN_STR \
        ${MOD_RES_DEFS:-} $SRC/$f.c | tools/sotn_str/target/release/sotn_str process --sjis |
        bin/cc1-psx-26 -G0 -w -funsigned-char -fpeephole -ffunction-cse \
            -fpcc-struct-return -fcommon -fverbose-asm -msoft-float -g -quiet \
            -mcpu=3000 -fgnu-linker -mgas -gcoff -O2 |
        bin/cmaspsx 2.34 |
        mipsel-linux-gnu-as -Iinclude -march=r3000 -mtune=r3000 -no-pad-sections \
            -O1 -G0 -o "$OUT/$c.o"
    objs+=("$OUT/$c.o")
done

# DRA's functions / data it uses (this build's addresses), else main SDK
: > "$OUT/syms.txt"
# (not the module's own: one of its files calls another's)
mipsel-linux-gnu-nm --defined-only "${objs[@]}" | awk 'NF == 3 {print $3}' | sort -u > "$OUT/own.txt"
for s in $(mipsel-linux-gnu-nm -u "${objs[@]}" | awk 'NF == 2 {print $2}' | sort -u |
    comm -23 - "$OUT/own.txt"); do
    a=$(mipsel-linux-gnu-nm build/us/dra.elf | awk -v s="$s" '$3==s{print $1}')
    if [ -z "$a" ]; then
        a=$(awk -v s="$s" '$1==s{sub(/;/,"",$3); sub(/^0x/,"",$3); print $3}' config/symbols.us.txt)
    fi
    if [ -z "$a" ] || [ "$(echo "$a" | wc -l)" != 1 ]; then
        echo "FAIL resident: $s not in dra.elf (or not once)"; exit 1
    fi
    echo "$s = 0x$a;" >> "$OUT/syms.txt"
done
HI_FILES=""
HI_IN=""
for h in $HI; do
    HI_FILES="$HI_FILES *$h.o"
    HI_IN="$HI_IN *$h.o(.text) *$h.o(.rodata*) *$h.o(.rdata) *$h.o(.data) *$h.o(.sdata)"
done
cat > "$OUT/resident.ld" <<EOF
SECTIONS {
    . = $ADDR;
    .text : { *(EXCLUDE_FILE($HI_FILES) .text) }
    .rodata : { *(EXCLUDE_FILE($HI_FILES) .rodata*) *(EXCLUDE_FILE($HI_FILES) .rdata) }
    .data : { *(EXCLUDE_FILE($HI_FILES) .data) *(EXCLUDE_FILE($HI_FILES) .sdata) }
    .bss : { *(.bss) *(.sbss) *(COMMON) }
    . = $HI_ADDR;
    .hi : { KEEP(*(.hi_head)) $HI_IN }
    /DISCARD/ : { *(.reginfo) *(.pdr) *(.mdebug*) *(.comment) *(.gnu*) *(.MIPS*) }
}
EOF
mipsel-linux-gnu-ld -nostdlib --no-check-sections -Map "$OUT/resident.map" \
    -T "$OUT/resident.ld" -T config/undefined_syms.us.txt -T "$OUT/syms.txt" \
    -o "$OUT/resident.elf" "${objs[@]}"
# it is read from the disc as is: .bss would not be cleared
sz=$(mipsel-linux-gnu-objdump -h "$OUT/resident.elf" | awk '$2==".bss"{print $3}')
if [ -n "$sz" ] && [ $((16#$sz)) -ne 0 ]; then
    echo "FAIL resident: .bss is not empty (initialise its statics)"; exit 3
fi
mipsel-linux-gnu-objcopy -O binary -j .text -j .rodata -j .data "$OUT/resident.elf" "$OUT/resident.bin"
mipsel-linux-gnu-objcopy -O binary -j .hi "$OUT/resident.elf" "$OUT/resident_hi.bin"
size=$(stat -c %s "$OUT/resident.bin")
hsize=$(stat -c %s "$OUT/resident_hi.bin")
if [ "$(od -An -tx4 -N4 "$OUT/resident_hi.bin" | tr -d ' ')" != "$(printf %08x $HI_MAGIC)" ]; then
    echo "FAIL resident: the high part's magic is not first"; exit 1
fi
if [ "$hsize" -gt $((HI_MAX)) ]; then
    echo "FAIL resident: high part $hsize bytes > MOD_RES_HI_MAX $((HI_MAX))"; exit 3
fi
if [ "$(od -An -tx4 -N4 "$OUT/resident.bin" | tr -d ' ')" != "$(printf %08x $MAGIC)" ]; then
    echo "FAIL resident: the header is not first"; exit 1
fi
if [ "$size" -gt $((LEN)) ]; then
    echo "FAIL resident: $size bytes > MOD_RES_LEN $((LEN))"; exit 3
fi
# its RAM ends where DRA starts
if [ $((ADDR + LEN)) -gt $((0x800A0000)) ]; then
    echo "FAIL resident: MOD_RES_ADDR + MOD_RES_LEN runs into DRA"; exit 1
fi
# PRECHECK=1 (build_disc.sh, before the game build): the sizes only, against
# the last build's DRA symbols (their addresses don't change the sizes)
if [ -n "${PRECHECK:-}" ]; then
    echo "resident pre-check: low $size bytes, free $((LEN - size)); high $hsize, free $((HI_MAX - hsize))"
    exit 0
fi
# the file: the low part (MOD_RES_LEN), then the high part (MOD_RES_HI_LEN)
cp "$OUT/resident.bin" build/us/ULTIMATE.BIN
truncate -s $((LEN)) build/us/ULTIMATE.BIN
cat "$OUT/resident_hi.bin" >> build/us/ULTIMATE.BIN
truncate -s $((LEN + HI_LEN)) build/us/ULTIMATE.BIN
# then the JP dub's text pack (MOD_LANG_AREA_LEN; read at boot into
# MOD_LANG_AREA, resident.c ModResBoot): built against this DRA's tables
python3 mods/sotn-ultimate/tools/gen_jp_retrans.py
cat build/us/jp_retrans.bin >> build/us/ULTIMATE.BIN
truncate -s $((LEN + HI_LEN + LANG_LEN)) build/us/ULTIMATE.BIN
echo "resident: $size bytes at $ADDR, ULTIMATE.BIN free $((LEN - size))"
echo "resident high: $hsize bytes at $HI_ADDR ($HI), free $((HI_MAX - hsize))"
