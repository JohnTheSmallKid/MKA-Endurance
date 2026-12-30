#include "restored.h"

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[4];
    int end;
} CourtyardArchive;

extern CourtyardArchive Restored_CourtyardArchive;

static ArchiveKey court_file  = { "courtyard.ssf",       &Restored_CourtyardArchive, 4, 0 };
static ArchiveKey court_arena = { "courtyard.sec",       &Restored_CourtyardArchive, 1, 0 };
static ArchiveKey court_mko   = { "courtyard.mko",       &Restored_CourtyardArchive, 3, 0 };
static ArchiveKey court_fx    = { "courtyard_fx.mko",    &Restored_CourtyardArchive, 3, 0 };
static ArchiveKey court_anims = { "courtyard_anims.sec", &Restored_CourtyardArchive, 2, 0 };

CourtyardArchive Restored_CourtyardArchive __attribute__((section(".data"))) = {
    &court_file, { 0, 0 },
    {
        { &court_arena, 0, 0 },
        { &court_mko,   0, 0 },
        { &court_fx,    0, 0 },
        { &court_anims, 0, 0 },
    },
    0
};

const char Restored_CourtyardScript[] = "courtyard.mko";

extern CourtyardArchive Restored_KuatanArchive;

static ArchiveKey kuatan_file  = { "kuatanpalace.ssf",       &Restored_KuatanArchive, 4, 0 };
static ArchiveKey kuatan_arena = { "kuatanpalace.sec",       &Restored_KuatanArchive, 1, 0 };
static ArchiveKey kuatan_mko   = { "kuatanpalace.mko",       &Restored_KuatanArchive, 3, 0 };
static ArchiveKey kuatan_fx    = { "kuatanpalace_fx.mko",    &Restored_KuatanArchive, 3, 0 };
static ArchiveKey kuatan_anims = { "kuatanpalace_anims.sec", &Restored_KuatanArchive, 2, 0 };

CourtyardArchive Restored_KuatanArchive __attribute__((section(".data"))) = {
    &kuatan_file, { 0, 0 },
    {
        { &kuatan_arena, 0, 0 },
        { &kuatan_mko,   0, 0 },
        { &kuatan_fx,    0, 0 },
        { &kuatan_anims, 0, 0 },
    },
    0
};

const char Restored_KuatanScript[] = "kuatanpalace.mko";

const int Restored_GuardBones[] = { 17, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0 };
