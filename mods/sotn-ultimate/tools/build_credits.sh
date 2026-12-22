#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-or-later
# SOTN Ultimate: the staff roll's additions, code and text
# (mods/sotn-ultimate/src/credits/credits_roll.c with gen_credits.py's
# build/us/mod/credits/credits_script.h) -> build/us/mod/credits/credits.bin,
# MOD_CREDITS_SIZE bytes, which build_disc.sh appends to ARC_F2.BIN after the
# char menu's code. The resident (src/credits/credits.c) reads it into
# DEMO_KEY_PTR before the ending's movie: linked there against DRA's
# symbols, header first, no .bss. Run after gen_credits.py and DRA's link.
set -euo pipefail
cd "$(dirname "$0")/../../.."
OUT=build/us/mod/credits
mkdir -p "$OUT"
H=mods/sotn-ultimate/include/mod_credits.h
dec() { grep -hoE "#define $1 (0x[0-9A-Fa-f]+|[0-9]+)" "$2" | awk '{print $3}'; }
MAGIC=$(dec MOD_CREDITS_MAGIC $H)
SIZE=$(dec MOD_CREDITS_SIZE $H)
ADDR=0x801E8000 # DEMO_KEY_PTR

VERSION=us mipsel-linux-gnu-cpp -I"$OUT" -Iinclude -Iinclude/psxsdk -Isrc/dra -lang-c \
    -undef -Wall -fno-builtin -Dmips -D__GNUC__=2 -D__OPTIMIZE__ -D__mips__ -D__mips \
    -Dpsx -D__psx__ -D__psx -D_PSYQ -D__EXTENSIONS__ -D_MIPSEL -D_LANGUAGE_C \
    -DLANGUAGE_C -DNO_LOGS -DHACKS -DUSE_INCLUDE_ASM -D_internal_version_us -DSOTN_STR \
    mods/sotn-ultimate/src/credits/credits_roll.c | tools/sotn_str/target/release/sotn_str process --sjis |
    bin/cc1-psx-26 -G0 -w -funsigned-char -fpeephole -ffunction-cse \
        -fpcc-struct-return -fcommon -fverbose-asm -msoft-float -g -quiet \
        -mcpu=3000 -fgnu-linker -mgas -gcoff -O2 |
    bin/cmaspsx 2.34 |
    mipsel-linux-gnu-as -Iinclude -march=r3000 -mtune=r3000 -no-pad-sections \
        -O1 -G0 -o "$OUT/credits_roll.o"

: > "$OUT/syms.txt"
for s in $(mipsel-linux-gnu-nm -u "$OUT/credits_roll.o" | awk '{print $2}'); do
    a=$(mipsel-linux-gnu-nm build/us/dra.elf | awk -v s="$s" '$3==s{print $1}')
    if [ -z "$a" ]; then # (main / SDK symbols: config/symbols.us.txt)
        a=$(awk -v s="$s" '$1==s{sub(/;/,"",$3); sub(/^0x/,"",$3); print $3}' config/symbols.us.txt)
    fi
    if [ -z "$a" ] || [ "$(echo "$a" | wc -l)" != 1 ]; then
        echo "FAIL credits: $s not in dra.elf (or not once)"; exit 1
    fi
    echo "$s = 0x$a;" >> "$OUT/syms.txt"
done
cat > "$OUT/credits_roll.ld" <<LD
SECTIONS {
    . = $ADDR;
    .text $ADDR : SUBALIGN(4) { *(.text) }
    .rodata : { *(.rodata*) *(.rdata) }
    .data : { *(.data) *(.sdata) }
    .bss : { *(.bss) *(.sbss) *(COMMON) }
    /DISCARD/ : { *(.reginfo) *(.pdr) *(.mdebug*) *(.comment) *(.gnu*) *(.MIPS*) }
}
LD
mipsel-linux-gnu-ld -nostdlib --no-check-sections -Map "$OUT/credits_roll.map" \
    -T "$OUT/credits_roll.ld" -T "$OUT/syms.txt" \
    -o "$OUT/credits_roll.elf" "$OUT/credits_roll.o"
sz=$(mipsel-linux-gnu-objdump -h "$OUT/credits_roll.elf" | awk '$2==".bss"{print $3}')
if [ -n "$sz" ] && [ $((16#$sz)) -ne 0 ]; then
    echo "FAIL credits: .bss is not empty (initialise its statics)"; exit 1
fi
mipsel-linux-gnu-objcopy -O binary -j .text -j .rodata -j .data "$OUT/credits_roll.elf" "$OUT/credits.bin"
size=$(stat -c %s "$OUT/credits.bin")
if [ "$(od -An -tx4 -N4 "$OUT/credits.bin" | tr -d ' ')" != "$(printf %08x $MAGIC)" ]; then
    echo "FAIL credits: the header is not first"; exit 1
fi
if [ "$size" -gt "$((SIZE))" ]; then
    echo "FAIL credits: $size bytes > MOD_CREDITS_SIZE $((SIZE))"; exit 1
fi
truncate -s $((SIZE)) "$OUT/credits.bin"
echo "credits: $size bytes (code and text) at $ADDR, $((SIZE - size)) free"
