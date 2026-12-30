PREFIX  = mips64r5900el-ps2-elf-
CC      = $(PREFIX)gcc
LD      = $(PREFIX)ld
OBJCOPY = $(PREFIX)objcopy
NM      = $(PREFIX)nm

.DEFAULT_GOAL = all

SRC = src
OUT = out

CFLAGS = -O2 -G0 -mno-abicalls -fno-pic -ffreestanding -nostdlib -fno-builtin -Wall -I$(SRC) -DOWN_SERVER -DINPUT_ONLINE
CODE_AREA_SIZE = 0x3B000
SMALL = morestages yinyang endurance_menu endurance_win endurance_banners endurance_loading frostroom endurance_swap
$(SMALL:%=$(OUT)/%.o): CFLAGS += -Os -fno-math-errno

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
	$(LD) --defsym=CODE_AREA_SIZE=$(CODE_AREA_SIZE) -T $(SRC)/endurance.ld -o $@ $(OBJECTS)
	$(NM) -n $@ > $(OUT)/endurance.map

$(OUT)/endurance.bin: $(OUT)/endurance.elf
	$(OBJCOPY) -O binary $< $@

$(OUT):
	mkdir -p $(OUT)

clean:
	rm -rf $(OUT)

.PHONY: all clean
