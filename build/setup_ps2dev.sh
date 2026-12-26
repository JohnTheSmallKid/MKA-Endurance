#!/bin/bash
set -e

if ! grep -q "PS2DEV=" ~/.bashrc; then
    cat >> ~/.bashrc <<'EOF'

export PS2DEV=$HOME/ps2dev
export PS2SDK=$PS2DEV/ps2sdk
export PATH=$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2DEV/dvp/bin:$PS2SDK/bin
EOF
fi

rm -rf ~/ps2dev_download ~/ps2dev_extract

export PATH=$PATH:$HOME/ps2dev/ee/bin
echo 'int add_two(int value) { return value + 2; }' > /tmp/ps2_test.c
mips64r5900el-ps2-elf-gcc -O2 -G0 -c /tmp/ps2_test.c -o /tmp/ps2_test.o
mips64r5900el-ps2-elf-objdump -d /tmp/ps2_test.o | tail -3
mips64r5900el-ps2-elf-gcc --version | head -1
