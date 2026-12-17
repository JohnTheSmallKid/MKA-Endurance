#!/bin/bash
# Compiles the Endurance PS2 code (src/) into build/out/endurance.elf and
# build/out/endurance.bin, linked to run at 0x009C4A00.
#
# Run from Windows:  wsl -e bash <the project folder, as WSL sees it>/build/build_code.sh
set -e

export PATH=$PATH:$HOME/ps2dev/ee/bin
PREFIX=mips64r5900el-ps2-elf-

PROJECT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$PROJECT/src"
OUT="$PROJECT/build/out"
mkdir -p "$OUT"
rm -f "$OUT"/*.o          # start clean so renamed/removed sources don't linger

# -G0: no small-data section (the game's $gp points at ITS data, not ours)
# -mno-abicalls -fno-pic: plain absolute calls into the game
# Floats: this compiler (n32) passes a float by argument position (a float
#   after two ints goes in $f14), the game wants them in $f12, $f13... in
#   order; the game functions that take floats after ints are called through
#   the small stubs in game_calls.S, which move them into place.
CFLAGS="-O2 -G0 -mno-abicalls -fno-pic -ffreestanding -nostdlib -fno-builtin -Wall -I$SRC ${EXTRA_CFLAGS:-}"   # EXTRA_CFLAGS: e.g. -DENDURANCE_TEST

OBJECTS=""
for source in "$SRC"/*.S "$SRC"/*.c; do
    [ -e "$source" ] || continue
    object="$OUT/$(basename "${source%.*}").o"
    ${PREFIX}gcc $CFLAGS -c "$source" -o "$object"
    OBJECTS="$OBJECTS $object"
done

${PREFIX}ld -T "$SRC/endurance.ld" -o "$OUT/endurance.elf" $OBJECTS
${PREFIX}objcopy -O binary "$OUT/endurance.elf" "$OUT/endurance.bin"
${PREFIX}nm -n "$OUT/endurance.elf" > "$OUT/endurance.map"

echo "built $(stat -c %s "$OUT/endurance.bin") bytes"
${PREFIX}objdump -d "$OUT/endurance.elf"
