/*
 * Khameleon, the Wii version's extra fighter.
 *
 * The PS2 numbers its fighters 0-61, then CAP (62, Kreate-A-Fighter) and
 * RANDOM (63). Character select stores 64 for "nobody picked yet"
 * (0x00137810), so she's 65.
 *
 * The character table (0x0059FE60, 20 bytes each: name, the .ssf's two
 * tables of contents, script, loading screen) is full, so it moves here.
 * The exe patch copies the game's 64 entries into
 * Restored_Characters, keeps 64 like the game has it, adds her at 65 and
 * points the 26 places that build the table's address here. The checks for
 * "character < 64" in front of it become "< 66".
 *
 * Her art and scripts are art/khameleon.ssf (the build makes
 * it from the Wii's). Its table of contents is below, the patcher fills in
 * where each group is.
 */

#include "restored.h"

typedef struct ArchiveKey {
    const char *name;
    const void *archive;
    int kind;                   /* 1 art, 2 animations, 3 script, 4 the file itself */
    int unused;
} ArchiveKey;

typedef struct {
    const ArchiveKey *key;
    unsigned int offset;
    unsigned int size;
} ArchiveGroup;

#define KHAMELEON_GROUPS 13

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[KHAMELEON_GROUPS];
    int end;
} CharacterArchive;

typedef struct {
    const char *name;
    const void *archive;        /* the .ssf's table of contents */
    const void *alt_archive;    /* the second look's (the same file for her) */
    const char *script;
    const char *loading_screen;
} Character;

extern CharacterArchive Restored_KhameleonArchive;

static const ArchiveKey key_file      = { "khameleon.ssf",           &Restored_KhameleonArchive, 4, 0 };
static const ArchiveKey key_sec       = { "khameleon.sec",           &Restored_KhameleonArchive, 1, 0 };
static const ArchiveKey key_ap        = { "khameleon_ap.sec",        &Restored_KhameleonArchive, 1, 0 };
static const ArchiveKey key_shared    = { "sh_khameleon.sec",        &Restored_KhameleonArchive, 1, 0 };
static const ArchiveKey key_mko       = { "khameleon.mko",           &Restored_KhameleonArchive, 3, 0 };
static const ArchiveKey key_fx        = { "khameleon_fx.mko",        &Restored_KhameleonArchive, 3, 0 };
static const ArchiveKey key_eagle     = { "eagleclaw.mko",           &Restored_KhameleonArchive, 3, 0 };
static const ArchiveKey key_kriss     = { "kham_kriss.mko",          &Restored_KhameleonArchive, 3, 0 };
static const ArchiveKey key_anims     = { "khameleon_anims.sec",     &Restored_KhameleonArchive, 2, 0 };
static const ArchiveKey key_caf       = { "caf_khameleon_anims.sec", &Restored_KhameleonArchive, 2, 0 };
static const ArchiveKey key_eagle_an  = { "eagleclaw_anims.sec",     &Restored_KhameleonArchive, 2, 0 };
static const ArchiveKey key_kriss_an  = { "kham_kriss_anims.sec",    &Restored_KhameleonArchive, 2, 0 };

/* the game's own keys for the two scripts every character file has. These
 * have to be the keys, not the name strings, or the game can't find them */
#define KEY_BLOOD_FX    ((const ArchiveKey *)0x005AEAD8)    /* its name: 0x00600B90 */
#define KEY_FIGHT_FX    ((const ArchiveKey *)0x005AEAC8)    /* its name: 0x00600B80 */

/* offsets and sizes get filled in by the exe patch from khameleon.ssf */
CharacterArchive Restored_KhameleonArchive __attribute__((section(".data"))) = {
    &key_file, { 0, 0 },
    {
        { &key_sec, 0, 0 }, { &key_ap, 0, 0 }, { &key_shared, 0, 0 },
        { &key_mko, 0, 0 }, { KEY_BLOOD_FX, 0, 0 }, { KEY_FIGHT_FX, 0, 0 },
        { &key_fx, 0, 0 }, { &key_eagle, 0, 0 }, { &key_kriss, 0, 0 },
        { &key_anims, 0, 0 }, { &key_caf, 0, 0 }, { &key_eagle_an, 0, 0 },
        { &key_kriss_an, 0, 0 },
    },
    0
};

const char Restored_KhameleonName[] = "KHAMELEON";
const char Restored_KhameleonScript[] = "khameleon.mko";
const char Restored_KhameleonHead[] = "HEAD_KHAMELEON";

/* 0-63 the game's, 64 the game's leftover, 65 Khameleon. Filled in by the exe patch */
Character Restored_Characters[CHARACTER_COUNT] __attribute__((section(".data")));

/*
 * The game's "is this character locked" (0x001892D0) only knows its 64-bit
 * unlock masks, so anything from 64 up counts as locked. Khameleon's always
 * open.
 */
int Restored_IsCharacterLocked(int character, int saved, int slot)
{
    if (character == CHARACTER_KHAMELEON)
        return 0;
    return IsCharacterLocked(character, saved, slot);
}
