PREFIX  = mips64r5900el-ps2-elf-
CC      = $(PREFIX)gcc
LD      = $(PREFIX)ld
OBJCOPY = $(PREFIX)objcopy
NM      = $(PREFIX)nm

SRC = src
OUT = out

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
