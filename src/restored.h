/*
 * Game addresses used by the restored content (PS2 Mortal Kombat: Armageddon,
 * SLUS_214.10). Found in the game's own code, SelectArchive (0x0026F070) was
 * already in ermaccer's MKAHook.
 */

#ifndef RESTORED_H
#define RESTORED_H

typedef unsigned long long u64;

/* ---- stages ------------------------------------------------------------ */

/* Stage numbers (the game's stage table at 0x005A09FC, 24 bytes each). */
#define STAGE_MONOLITH_OF_DELIA     29      /* kon_obelisk_02.mko, Konquest only */
#define STAGE_MONOLITH_OF_ARGUS     35      /* kon_obelisk_01.mko, Konquest only */
#define STAGE_PIT                   54      /* was kart_test_derby; pit.c */
#define STAGE_NEXUS                 55      /* was kart_track_straightaway; nexus.c */
#define STAGE_COUNT                 57      /* IsStageLocked treats 57 and up as locked */

/* What decides which stages are unlocked (read by IsStageLocked, 0x00141770). */
#define STAGE_SETTINGS              (*(volatile unsigned char *)0x00660084)
#define STAGES_UNLOCKED_SAVED       (*(volatile u64 *)0x00660518)
#define STAGES_UNLOCKED_GAME        (*(volatile u64 *)0x0064C330)   /* $gp - 0x7DC0 */

/* ---- loading files ---------------------------------------------------------- */

/*
 * Every .ssf archive has a table of contents in the exe, and the loader works
 * on the one selected last. The game keeps the selected one here.
 */
#define SELECTED_ARCHIVE            (*(void *volatile *)0x0064E998)  /* $gp - 0x5758 */

#define SelectArchive(toc)          ((void (*)(void *))0x0026F070)(toc)
#define FindGroupInArchive(name)    ((void *(*)(const char *))0x0026EC40)(name)
#define LoadGroupByName(pool, name, wait) \
    ((int (*)(int, const char *, int))0x0019A740)(pool, name, wait)
#define FinishLoading(pool)         ((void (*)(int))0x0019B3E0)(pool)

/* Tables of contents of the Konquest levels the two Monoliths are in. */
#define OBELISK_01_ARCHIVE          ((void *)0x00611830)    /* obelisk_01.ssf */
#define OBELISK_02_ARCHIVE          ((void *)0x00613D80)    /* obelisk_02.ssf */

/* ---- characters ------------------------------------------------------------ */

#define CHARACTER_KHAMELEON         65      /* khameleon.c; 64 = "nothing picked" */
#define CHARACTER_COUNT             66
#define IsCharacterLocked(character, saved, slot) \
    ((int (*)(int, int, int))0x001892D0)(character, saved, slot)

#endif
