#ifndef RESTORED_H
#define RESTORED_H

#include "shared.h"

typedef unsigned long long u64;

#define STAGE_MONOLITH_OF_DELIA     29
#define STAGE_MONOLITH_OF_ARGUS     35
#define STAGE_PIT                   54
#define STAGE_NEXUS                 55
#define STAGE_COUNT                 57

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

#define LOOK_COUNT                  19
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
int Restored_NextModel(char *player);
void Restored_NextColours(char *player);
int Restored_HasOnePalette(char *player);
void Restored_WearLook(char *player);
void Restored_DressCpu(char *cpu, int roll);
const char *Restored_NameOf(char *player, const char *name);

#endif
