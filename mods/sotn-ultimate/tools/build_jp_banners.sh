#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate: the Japanese dub's area name banners (include/mod/
# jp_banner.h): the popup's code (mods/sotn-ultimate/src/banners/
# jp_banner.c, linked at MOD_JPB_ADDR against DRA's symbols, header first,
# no .bss), then mods/sotn-ultimate/tools/jp_banners.py: one MOD_JPB_SIZE
# file per area (that code, the area's header fields and picture) ->
# build/us/mod/jpb/JPB.BIN, and the resident's table ->
# build/us/mod/resident/jp_banners.h (so run it before build_resident.sh).
# build_disc.sh appends JPB.BIN to ARC_F2.BIN after the Bestiary's screen
# (usage: build_jp_banners.sh [--append]: --append does that, checking the
# sector the resident reads).
set -euo pipefail
cd "$(dirname "$0")/../../.."
OUT=build/us/mod/jpb
mkdir -p "$OUT" build/us/mod/resident
H=mods/sotn-ultimate/include/mod/jp_banner.h
num() { grep -hoE "#define $1 0x[0-9A-Fa-f]+" "$2" | awk '{print $3}'; }
ADDR=$(num MOD_JPB_ADDR $H)
MAGIC=$(num MOD_JPB_MAGIC $H)

if [ "${1:-}" = "--append" ]; then
    # after the Bestiary's screen (build_bestiary.sh --append): the sector
    # the resident reads (jp_banner_load.c JPB_SECTOR)
    dec() { grep -hoE "#define $1 (0x[0-9A-Fa-f]+|[0-9]+)" "$2" | awk '{print $3}'; }
    CRS=$(dec MOD_CREDITS_SECTOR mods/sotn-ultimate/include/mod_credits.h)
    CRL=$(dec MOD_CREDITS_SIZE mods/sotn-ultimate/include/mod_credits.h)
    BSZ=$(num MOD_BEST_SIZE mods/sotn-ultimate/src/bestiary/bestiary.h)
    cur=$(stat -c %s build/us/ARC_F2.BIN)
    want=$(( (CRS + CRL / 0x800 + BSZ / 0x800) * 0x800 ))
    if [ "$cur" -ne "$want" ]; then
        echo "FAIL jp banners: ARC_F2.BIN is $cur bytes, the resident reads from $want"; exit 1
    fi
    cat "$OUT/JPB.BIN" >> build/us/ARC_F2.BIN
    echo "jp banners: ARC_F2.BIN sector $((cur / 0x800)), $(stat -c %s "$OUT/JPB.BIN") bytes"
    exit 0
fi

VERSION=us mipsel-linux-gnu-cpp -Iinclude -Iinclude/psxsdk -Isrc/dra -lang-c \
    -undef -Wall -fno-builtin -Dmips -D__GNUC__=2 -D__OPTIMIZE__ -D__mips__ -D__mips \
    -Dpsx -D__psx__ -D__psx -D_PSYQ -D__EXTENSIONS__ -D_MIPSEL -D_LANGUAGE_C \
    -DLANGUAGE_C -DNO_LOGS -DHACKS -DUSE_INCLUDE_ASM -D_internal_version_us -DSOTN_STR \
    mods/sotn-ultimate/src/banners/jp_banner.c | tools/sotn_str/target/release/sotn_str process --sjis |
    bin/cc1-psx-26 -G0 -w -funsigned-char -fpeephole -ffunction-cse \
        -fpcc-struct-return -fcommon -fverbose-asm -msoft-float -g -quiet \
        -mcpu=3000 -fgnu-linker -mgas -gcoff -O2 |
    bin/cmaspsx 2.34 |
    mipsel-linux-gnu-as -Iinclude -march=r3000 -mtune=r3000 -no-pad-sections \
        -O1 -G0 -o "$OUT/jp_banner.o"

: > "$OUT/syms.txt"
for s in $(mipsel-linux-gnu-nm -u "$OUT/jp_banner.o" | awk '{print $2}'); do
    a=$(mipsel-linux-gnu-nm build/us/dra.elf | awk -v s="$s" '$3==s{print $1}')
    if [ -z "$a" ]; then # (main / SDK symbols: config/symbols.us.txt)
        a=$(awk -v s="$s" '$1==s{sub(/;/,"",$3); sub(/^0x/,"",$3); print $3}' config/symbols.us.txt)
    fi
    if [ -z "$a" ] || [ "$(echo "$a" | wc -l)" != 1 ]; then
        echo "FAIL jp banners: $s not in dra.elf (or not once)"; exit 1
    fi
    echo "$s = 0x$a;" >> "$OUT/syms.txt"
done
cat > "$OUT/jp_banner.ld" <<LD
SECTIONS {
    . = $ADDR;
    .text $ADDR : SUBALIGN(4) { *(.text) }
    .rodata : { *(.rodata*) *(.rdata) }
    .data : { *(.data) *(.sdata) }
    .bss : { *(.bss) *(.sbss) *(COMMON) }
    /DISCARD/ : { *(.reginfo) *(.pdr) *(.mdebug*) *(.comment) *(.gnu*) *(.MIPS*) }
}
LD
mipsel-linux-gnu-ld -nostdlib --no-check-sections -Map "$OUT/jp_banner.map" \
    -T "$OUT/jp_banner.ld" -T "$OUT/syms.txt" \
    -o "$OUT/jp_banner.elf" "$OUT/jp_banner.o"
sz=$(mipsel-linux-gnu-objdump -h "$OUT/jp_banner.elf" | awk '$2==".bss"{print $3}')
if [ -n "$sz" ] && [ $((16#$sz)) -ne 0 ]; then
    echo "FAIL jp banners: .bss is not empty (initialise its statics)"; exit 1
fi
mipsel-linux-gnu-objcopy -O binary -j .text -j .rodata -j .data "$OUT/jp_banner.elf" "$OUT/jp_banner.bin"
if [ "$(od -An -tx4 -N4 "$OUT/jp_banner.bin" | tr -d ' ')" != "$(printf %08x $MAGIC)" ]; then
    echo "FAIL jp banners: the header is not first"; exit 1
fi
.venv/bin/python mods/sotn-ultimate/tools/jp_banners.py table build/us/mod/resident/jp_banners.h
.venv/bin/python mods/sotn-ultimate/tools/jp_banners.py files "$OUT/jp_banner.elf" "$OUT/jp_banner.bin" \
    "$OUT/JPB.BIN" "$OUT/preview.png"
