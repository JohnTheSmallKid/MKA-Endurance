#include "restored.h"

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[3];
    int end;
} AllianceArchive;

extern AllianceArchive Restored_WuShiArchive, Restored_LavaShrineArchive, Restored_MolochLairArchive;

static ArchiveKey wushi_file  = { "canvastraining.ssf",    &Restored_WuShiArchive, 4, 0 };
static ArchiveKey wushi_arena = { "linkuei_fa.sec",        &Restored_WuShiArchive, 1, 0 };
static ArchiveKey wushi_mko   = { "canvastraining.mko",    &Restored_WuShiArchive, 3, 0 };
static ArchiveKey wushi_fx    = { "icepalace_arena_fx.mko", &Restored_WuShiArchive, 3, 0 };

static ArchiveKey lava_file   = { "lavashrine.ssf",        &Restored_LavaShrineArchive, 4, 0 };
static ArchiveKey lava_arena  = { "linkuei_fa.sec",        &Restored_LavaShrineArchive, 1, 0 };
static ArchiveKey lava_mko    = { "lavashrine.mko",        &Restored_LavaShrineArchive, 3, 0 };
static ArchiveKey lava_fx     = { "icepalace_arena_fx.mko", &Restored_LavaShrineArchive, 3, 0 };

static ArchiveKey moloch_file  = { "molochlair.ssf",        &Restored_MolochLairArchive, 4, 0 };
static ArchiveKey moloch_arena = { "linkuei_fa.sec",        &Restored_MolochLairArchive, 1, 0 };
static ArchiveKey moloch_mko   = { "molochlair.mko",        &Restored_MolochLairArchive, 3, 0 };
static ArchiveKey moloch_fx    = { "icepalace_arena_fx.mko", &Restored_MolochLairArchive, 3, 0 };

AllianceArchive Restored_WuShiArchive __attribute__((section(".data"))) = {
    &wushi_file, { 0, 0 },
    { { &wushi_arena, 0, 0 }, { &wushi_mko, 0, 0 }, { &wushi_fx, 0, 0 } },
    0
};

AllianceArchive Restored_LavaShrineArchive __attribute__((section(".data"))) = {
    &lava_file, { 0, 0 },
    { { &lava_arena, 0, 0 }, { &lava_mko, 0, 0 }, { &lava_fx, 0, 0 } },
    0
};

AllianceArchive Restored_MolochLairArchive __attribute__((section(".data"))) = {
    &moloch_file, { 0, 0 },
    { { &moloch_arena, 0, 0 }, { &moloch_mko, 0, 0 }, { &moloch_fx, 0, 0 } },
    0
};

const char Restored_WuShiScript[] = "canvastraining.mko";
const char Restored_LavaShrineScript[] = "lavashrine.mko";
const char Restored_MolochLairScript[] = "molochlair.mko";

#define CURRENT_STAGE           (*(volatile int *)0x00660094)
#define FIRST_TREE              7
#define MoveShapes(object, part, moves, repeats) \
    ((void *(*)(void *, int, const ShapeMoves *, int))0x00158730)(object, part, moves, repeats)

typedef struct {
    unsigned short frame;
    unsigned char from, to;
    float amount;
} ShapeKey;

typedef struct {
    int last;
    const ShapeKey *keys;
} ShapeMoves;

#define FLAP(n, from, to) \
    { 24 * (n) + 6, from, to, 0.25f }, { 24 * (n) + 12, from, to, 0.5f }, \
    { 24 * (n) + 18, from, to, 0.75f }, { 24 * (n) + 24, from, to, 1.0f }
static const ShapeKey banner_keys[] = {
    { 0, 1, 2, 0.0f }, FLAP(0, 1, 2), FLAP(1, 2, 3), FLAP(2, 3, 4), FLAP(3, 4, 5), FLAP(4, 5, 6), FLAP(5, 6, 1)
};
static const ShapeKey tree_keys[] = {
    { 0, 1, 2, 0.0000f }, { 4, 1, 2, 0.0980f }, { 8, 1, 2, 0.1951f }, { 12, 1, 2, 0.2903f },
    { 16, 1, 2, 0.3827f }, { 20, 1, 2, 0.4714f }, { 24, 1, 2, 0.5556f }, { 28, 1, 2, 0.6344f },
    { 32, 1, 2, 0.7071f }, { 36, 1, 2, 0.7730f }, { 40, 1, 2, 0.8315f }, { 44, 1, 2, 0.8819f },
    { 48, 1, 2, 0.9239f }, { 52, 1, 2, 0.9569f }, { 56, 1, 2, 0.9808f }, { 60, 1, 2, 0.9952f },
    { 64, 1, 2, 1.0000f },
};
static const ShapeMoves banner_moves = { sizeof(banner_keys) / sizeof(banner_keys[0]) - 1, banner_keys };
static const ShapeMoves tree_moves = { sizeof(tree_keys) / sizeof(tree_keys[0]) - 1, tree_keys };

void *Restored_MoveShapes(void *object, int part, const ShapeMoves *moves, int repeats)
{
    if (CURRENT_STAGE == STAGE_WU_SHI)
        moves = part >= FIRST_TREE ? &tree_moves : &banner_moves;
    return MoveShapes(object, part, moves, repeats);
}
