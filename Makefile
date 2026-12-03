# Builds endurance.bin, the Endurance code that gets loaded into the game at
# 0x009C4A00. Needs the ps2dev EE toolchain (mips64r5900el-ps2-elf-) on PATH.
#
#   make            normal build
#   make TEST=1     test build: opponents barely have any health and don't fight back

PREFIX  = mips64r5900el-ps2-elf-
CC      = $(PREFIX)gcc
LD      = $(PREFIX)ld
OBJCOPY = $(PREFIX)objcopy
NM      = $(PREFIX)nm

SRC = src
OUT = out

# -G0: no small-data section (the game's $gp points at its own data)
# -mno-abicalls -fno-pic: plain absolute calls into the game
CFLAGS = -O2 -G0 -mno-abicalls -fno-pic -ffreestanding -nostdlib -fno-builtin -Wall -I$(SRC)
ifdef TEST
CFLAGS += -DENDURANCE_TEST
endif

SOURCES = $(wildcard $(SRC)/*.S) $(wildcard $(SRC)/*.c)
OBJECTS = $(patsubst $(SRC)/%,$(OUT)/%.o,$(basename $(SOURCES)))

all: $(OUT)/endurance.bin

$(OUT)/%.o: $(SRC)/%.c $(wildcard $(SRC)/*.h) | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/%.o: $(SRC)/%.S | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/endurance.elf: $(OBJECTS) $(SRC)/endurance.ld
	$(LD) -T $(SRC)/endurance.ld -o $@ $(OBJECTS)
	$(NM) -n $@ > $(OUT)/endurance.map

$(OUT)/endurance.bin: $(OUT)/endurance.elf
	$(OBJCOPY) -O binary $< $@

$(OUT):
	mkdir -p $(OUT)

clean:
	rm -rf $(OUT)

.PHONY: all clean
