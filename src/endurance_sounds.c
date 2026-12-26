#include "game.h"
#include "endurance.h"

#define SOUND_TABLE             ((volatile unsigned int *)0x005C0D20)
#define SOUND_TABLE_ENTRIES     0x25B8
#define BORROWED_ENTRY          (SOUND_TABLE_ENTRIES - 1)
#define PlaySoundNormally       ((int (*)(int sound))0x0012BF10)

#define ENDURANCE_SOUND_BANK    9

static const unsigned int endurance_sound_words[ENDURANCE_SOUND_COUNT] = {
    0x1CFA0111, 0x1CFA0112, 0x1CFA0113, 0x1CFA0114, 0x1CFA0115,
    0x1CFA0116, 0x1CFA0117, 0x1CFA0118, 0x1CFA0119, 0x1CFA011A,
    0x1CFC811B, 0x1CFC811C, 0x04F6411F, 0x04F64120, 0x04F64121,
    0x1C8B2122, 0x1C896123,
    0x38FC8124, 0x38FC8125, 0x38FC8126, 0x38FC8127, 0x38FC8128, 0x38FC8129, 0x38FC812A,
};

int Endurance_PlaySound(int sound)
{
    unsigned int entry = sound & 0xFFFF, saved;
    int result;

    if (sound == SOUND_NONE || entry < SOUND_TABLE_ENTRIES ||
        entry >= SOUND_TABLE_ENTRIES + ENDURANCE_SOUND_COUNT)
        return PlaySoundNormally(sound);

    saved = SOUND_TABLE[BORROWED_ENTRY];
    SOUND_TABLE[BORROWED_ENTRY] = endurance_sound_words[entry - SOUND_TABLE_ENTRIES];
    result = PlaySoundNormally((ENDURANCE_SOUND_BANK << 16) | BORROWED_ENTRY);
    SOUND_TABLE[BORROWED_ENTRY] = saved;
    return result;
}
