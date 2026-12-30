#ifndef RESTORED_H
#define RESTORED_H

#include "shared.h"

typedef unsigned long long u64;

#define STAGE_MONOLITH_OF_DELIA     29
#define STAGE_MONOLITH_OF_ARGUS     35
#define STAGE_FROST_ROOM            53
#define STAGE_PIT                   54
#define STAGE_NEXUS                 55
#define STAGE_RANDOM                56
#define STAGE_SPIKE_ROOM            57
#define STAGE_COURTYARD             58
#define STAGE_KUATAN                59
#define STAGE_WU_SHI                60
#define STAGE_LAVA_SHRINE           61
#define STAGE_MOLOCH_LAIR           62
#define STAGE_LIVING_FOREST         63
#define STAGE_PORTAL                64
#define STAGE_FORTRESS              65
#define STAGE_DEAD_POOL             66
#define STAGE_LOST_TOMB             67
#define STAGE_YIN_YANG              68
#define STAGE_COUNT                 69
#define STAGE_ENTRY_WORDS           6
extern unsigned int Restored_StageTable[STAGE_COUNT][STAGE_ENTRY_WORDS];

#define STAGE_SETTINGS              (*(volatile unsigned char *)0x00660084)
#define STAGES_UNLOCKED_SAVED       (*(volatile u64 *)0x00660518)
#define STAGES_UNLOCKED_GAME        (*(volatile u64 *)0x0064C330)

#define SELECTED_ARCHIVE            (*(void *volatile *)0x0064E998)

#define LoadGroupByName(pool, name, wait) \
    ((int (*)(int, const char *, int))0x0019A740)(pool, name, wait)

typedef struct ArchiveKey {
    const char *name;
    const void *archive;
    int kind;
    int unused;
} ArchiveKey;

typedef struct {
    const ArchiveKey *key;
    unsigned int offset;
    unsigned int size;
} ArchiveGroup;

#define OBELISK_01_ARCHIVE          ((void *)0x00611830)
#define OBELISK_02_ARCHIVE          ((void *)0x00613D80)

#define CHARACTER_KHAMELEON         65
#define CHARACTER_COUNT             66

#define LOOK_COUNT                  20

enum {
    LOOK_SKULL_SCORPION = 8,
    LOOK_MONSTER = 14,
    LOOK_RED_SMOKE = 16,
    LOOK_GHOST = 18,
    LOOK_GREEN_MONSTER = 20
};
#define IS_MONSTER(look)            ((look) == LOOK_MONSTER || (look) == LOOK_GREEN_MONSTER)

#define LOOK_GROUPS                 14
#define LOOK_KEYS                   4

typedef struct {
    int character;
    int alt;
    int model;
    const char *file;
    ArchiveKey keys[1 + LOOK_KEYS];
    struct {
        const ArchiveKey *file;
        int unused[2];
        ArchiveGroup groups[LOOK_GROUPS];
        int end;
    } archive;
} Look;

#define ALT_COSTUME                 0x01
#define ALT_PALETTE                 0x02

extern Look Restored_Looks[LOOK_COUNT];
void Restored_SelectBlink(char *player);
void Restored_EyeGlow(char *body, int on);
int Restored_LookOn(char *player);
void Restored_SetLook(char *player, int look);
void Restored_ForgetPick(char *player);
int Restored_NextModel(char *player);
void Restored_NextColours(char *player);
int Restored_HasOnePalette(char *player);
void Restored_WearLook(char *player);
int Restored_Scream(int fighter);
void Restored_StopScream(void);
void Restored_EndScreams(void);
void Restored_TrapFade(int frames, int sound);
void Restored_DressCpu(char *cpu, int roll);
const char *Restored_NameOf(char *player, const char *name);

int Restored_IsColumnPart(int part);

int Restored_KlassicSound(int id);
void Restored_ForgetKlassic(void);

#endif
