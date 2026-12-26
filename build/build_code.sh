#!/bin/bash
set -e

export PATH=$PATH:$HOME/ps2dev/ee/bin
PREFIX=mips64r5900el-ps2-elf-

PROJECT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$PROJECT/src"
OUT="$PROJECT/build/out"
mkdir -p "$OUT"
rm -f "$OUT"/*.o

CFLAGS="-O2 -G0 -mno-abicalls -fno-pic -ffreestanding -nostdlib -fno-builtin -Wall -I$SRC ${EXTRA_CFLAGS:-}"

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
