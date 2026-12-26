#include "restored.h"

#define IsCharacterLocked       ((int (*)(int character, int saved, int slot))0x001892D0)
#define KHAMELEON_GROUPS        13

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[KHAMELEON_GROUPS];
    int end;
} CharacterArchive;

typedef struct {
    const char *name;
    const void *archive;
    const void *alt_archive;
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

#define KEY_BLOOD_FX    ((const ArchiveKey *)0x005AEAD8)
#define KEY_FIGHT_FX    ((const ArchiveKey *)0x005AEAC8)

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

Character Restored_Characters[CHARACTER_COUNT] __attribute__((section(".data")));

int Restored_IsCharacterLocked(int character, int saved, int slot)
{
    if (character == CHARACTER_KHAMELEON)
        return 0;
    return IsCharacterLocked(character, saved, slot);
}
