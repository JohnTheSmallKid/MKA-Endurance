#include "game.h"
#include "restored.h"

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[3];
    int end;
} FrostRoomArchive;

extern FrostRoomArchive Restored_FrostRoomArchive;

static ArchiveKey frost_file  = { "frostroom.ssf",          &Restored_FrostRoomArchive, 4, 0 };
static ArchiveKey frost_arena = { "linkuei_fa.sec",         &Restored_FrostRoomArchive, 1, 0 };
static ArchiveKey frost_mko   = { "frostroom.mko",          &Restored_FrostRoomArchive, 3, 0 };
static ArchiveKey frost_fx    = { "icepalace_arena_fx.mko", &Restored_FrostRoomArchive, 3, 0 };

FrostRoomArchive Restored_FrostRoomArchive __attribute__((section(".data"))) = {
    &frost_file, { 0, 0 },
    {
        { &frost_arena, 0, 0 },
        { &frost_mko,   0, 0 },
        { &frost_fx,    0, 0 },
    },
    0
};

const char Restored_FrostRoomScript[] = "frostroom.mko";

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[4];
    int end;
} SpikeRoomArchive;

extern SpikeRoomArchive Restored_SpikeRoomArchive;

static ArchiveKey spike_file  = { "spikeroom.ssf",          &Restored_SpikeRoomArchive, 4, 0 };
static ArchiveKey spike_arena = { "linkuei_fa.sec",         &Restored_SpikeRoomArchive, 1, 0 };
static ArchiveKey spike_mko   = { "spikeroom.mko",          &Restored_SpikeRoomArchive, 3, 0 };
static ArchiveKey spike_fx    = { "icepalace_arena_fx.mko", &Restored_SpikeRoomArchive, 3, 0 };
static ArchiveKey spike_anims = { "spikeroom_anims.sec",    &Restored_SpikeRoomArchive, 2, 0 };

SpikeRoomArchive Restored_SpikeRoomArchive __attribute__((section(".data"))) = {
    &spike_file, { 0, 0 },
    {
        { &spike_arena, 0, 0 },
        { &spike_mko,   0, 0 },
        { &spike_fx,    0, 0 },
        { &spike_anims, 0, 0 },
    },
    0
};

const char Restored_SpikeRoomScript[] = "spikeroom.mko";

typedef struct { float x, y, z, radius; } Sphere;

#define CURRENT_STAGE           (*(volatile int *)0x00660094)
#define BACKGROUND              (*(char *volatile *)0x006600AC)
#define FIGHT_CAMERA            (*(char *volatile *)0x0069EAE0)
#define DRAWN_OBJECTS           ((void *)0x0064E024)
#define ForEachObject           ((int (*)(void (*)(char *), void *))0x0012F4E0)
#define DrawObject              ((void (*)(char *))0x0031DB60)
#define FrameMatrix             ((char *(*)(void *))0x001A7580)
#define PieceBounds             ((const Sphere *(*)(char *))0x001C9520)
#define SetPieceAlpha           ((void (*)(char *piece, int alpha))0x00186A00)

#define OBJECT_MODEL(object)    (*(char **)((object) + 0x1C))
#define MODEL_PIECES            0x08
#define PIECE_LINK              0x40
#define PIECE_FLAGS(piece)      (*(volatile unsigned char *)((piece) + 2))
#define PIECE_SHOWN             0x04
#define PIECE_GEOMETRY(piece)   (*(char **)((piece) + 0x18))
#define MATERIALS(geometry)     (*(unsigned char ***)((geometry) + 0x20))
#define MATERIAL_COUNT(geometry) (*(int *)((geometry) + 0x24))
#define MATERIAL_ALPHA(material) ((material)[7])
#define MATERIAL_RED(material)  ((material)[4])
#define OUTER_RED               254
#define ICE_RED                 253
#define ICE_ALPHA               120
#define FRAME(thing)            (*(void **)((thing) + 4))

#define PIECE_EXTRA(piece)      ((piece) + *(int *)0x0064C5FC)
#define DRAWN_LAST              0x80000000u
#define EXTRA_FLAGS(extra)      (*(unsigned int *)(extra))
#define EXTRA_SETTINGS(extra)   (*(char **)((extra) + 8))
#define SETTINGS_LAYER(settings) (*(int *)((settings) + 0x10))
#define LAYER_NORMAL            0x2A
#define LAYER_SEE_THROUGH       0x2D

enum { RIGHT_WALL, LEFT_WALL, DOOR_WALL, BACK_WALL, ALTAR, WALL_COUNT };

#define SIDE_AT                 12.7f
#define DOOR_AT                 21.4f
#define CORNER_AT               19.05f
#define BACK_AT                 -25.0f
#define ALTAR_AT                -20.2f
#define SLANT                   0.7071f

#define BLOCKS_AT               0.7f
#define BACK_AGAIN              0.3f
#define FADE_STEP               0.125f

#define MOST_PIECES             128
static unsigned int solid[MOST_PIECES / 32];

static float gone[WALL_COUNT];
static int is_behind[WALL_COUNT];

static char *shown_model;

static float Least(float a, float b)
{
    return a < b ? a : b;
}

static float Most(float a, float b)
{
    return a > b ? a : b;
}

static void FadeWall(int wall, float past)
{
    is_behind[wall] = past > (is_behind[wall] ? -BACK_AGAIN : 0.0f);
    if (is_behind[wall])
        gone[wall] = Most(Least(gone[wall] + FADE_STEP, 1.0f), Least(past / BLOCKS_AT, 1.0f));
    else
        gone[wall] = Most(gone[wall] - FADE_STEP, 0.0f);
}

static void FadeWalls(void)
{
    const float *matrix = (const float *)FrameMatrix(FRAME(FIGHT_CAMERA));
    float x = matrix[12], z = matrix[14];
    float right_corner = (z + x) * SLANT - CORNER_AT;
    float left_corner = (z - x) * SLANT - CORNER_AT;

    FadeWall(RIGHT_WALL, Most(x - SIDE_AT, right_corner));
    FadeWall(LEFT_WALL, Most(-x - SIDE_AT, left_corner));
    FadeWall(DOOR_WALL, Most(z - DOOR_AT, Most(left_corner, right_corner)));
    FadeWall(BACK_WALL, BACK_AT - z);
    FadeWall(ALTAR, ALTAR_AT - z);
}

#define ROUND_AT                17.4f
#define ARCH_AT                 18.8f
#define ARCH_DOOR               3.4f
#define ON_THAT_SIDE            0.55f
#define WALLS_FROM              12.0f

static void FadeRoundWall(void)
{
    const float *matrix = (const float *)FrameMatrix(FRAME(FIGHT_CAMERA));
    float x = matrix[12], z = matrix[14];
    float away = __builtin_sqrtf(x * x + z * z);
    float side = ON_THAT_SIDE * away;
    float past = away - ROUND_AT;
    float past_arch = x > -ARCH_DOOR && x < ARCH_DOOR ? past : away - ARCH_AT;

    FadeWall(RIGHT_WALL, x > side ? past : -1.0f);
    FadeWall(LEFT_WALL, -x > side ? past : -1.0f);
    FadeWall(DOOR_WALL, z > side ? past_arch : -1.0f);
    FadeWall(BACK_WALL, -z > side ? past_arch : -1.0f);
}

static float HowGoneRound(const Sphere *piece)
{
    float x = piece->x, z = piece->z;

    if (x * x + z * z < WALLS_FROM * WALLS_FROM)
        return 0.0f;
    if (x > z && x > -z)
        return gone[RIGHT_WALL];
    if (-x > z && -x > -z)
        return gone[LEFT_WALL];
    return z > 0.0f ? gone[DOOR_WALL] : gone[BACK_WALL];
}

#define COLUMN_AT               4.0f
#define COLUMN_COUNT            4
#define COLUMN_REACH            1.5f
#define NOT_BEHIND              0.8f
#define CAMERA_SIDE             -1.5f
#define OUTSIDE                 COLUMN_COUNT
#define LAIR_WALL_AT            12.4f
#define LAIR_WALLS_FROM         13.0f
#define FLAT_HEIGHT             1.0f
#define BESIDE                  0.64f
#define FULLY_THERE             0.76f

static float camera_x, camera_z, camera_away;

static void FadeLair(void)
{
    const float *matrix = (const float *)FrameMatrix(FRAME(FIGHT_CAMERA));
    float to_x, to_z, length;
    int i;

    camera_x = matrix[12];
    camera_z = matrix[14];
    camera_away = __builtin_sqrtf(camera_x * camera_x + camera_z * camera_z);
    FadeWall(OUTSIDE, camera_away - LAIR_WALL_AT);

    if (!PLAYER_1->body || !PLAYER_2->body)
        return;
    to_x = (BODY_POSITION(PLAYER_1->body)->x + BODY_POSITION(PLAYER_2->body)->x) * 0.5f - camera_x;
    to_z = (BODY_POSITION(PLAYER_1->body)->z + BODY_POSITION(PLAYER_2->body)->z) * 0.5f - camera_z;
    length = Most(__builtin_sqrtf(to_x * to_x + to_z * to_z), 0.1f);
    to_x /= length;
    to_z /= length;
    for (i = 0; i < COLUMN_COUNT; i++) {
        float x = (i & 1 ? -COLUMN_AT : COLUMN_AT) - camera_x;
        float z = (i & 2 ? -COLUMN_AT : COLUMN_AT) - camera_z;
        float ahead = x * to_x + z * to_z;
        float beside = x * to_z - z * to_x;

        if (beside < 0.0f)
            beside = -beside;
        FadeWall(i, Least(COLUMN_REACH - beside, Least(length - NOT_BEHIND - ahead, ahead - CAMERA_SIDE)));
    }
}

static float HowGoneLair(const Sphere *piece)
{
    float x = piece->x, z = piece->z;
    float away = __builtin_sqrtf(x * x + z * z);
    float facing;

    if (away < 1.0f)
        return 0.0f;
    if (away < LAIR_WALLS_FROM)
        return gone[(x < 0.0f ? 1 : 0) + (z < 0.0f ? 2 : 0)];
    if (piece->y < FLAT_HEIGHT)
        return 0.0f;
    facing = (x * camera_x + z * camera_z) / (away * Most(camera_away, 1.0f));
    return gone[OUTSIDE] * Most(Least((facing - BESIDE) / (FULLY_THERE - BESIDE), 1.0f), 0.0f);
}

static int IsAnyGone(void)
{
    int i;

    for (i = 0; i < WALL_COUNT; i++)
        if (gone[i] > 0.0f)
            return 1;
    return 0;
}

static float HowGone(const Sphere *piece)
{
    float most = 0.0f;

    if (piece->y > 14.4f && piece->x > -4.0f && piece->x < 4.0f)
        return 0.0f;
    if (piece->x > 6.4f)
        most = Most(most, gone[RIGHT_WALL]);
    if (piece->x < -6.4f)
        most = Most(most, gone[LEFT_WALL]);
    if (piece->z > 18.0f)
        most = Most(most, gone[DOOR_WALL]);
    if (piece->z < -24.0f)
        most = Most(most, gone[BACK_WALL]);
    else if (piece->z < -20.5f && piece->x > -3.0f && piece->x < 3.0f)
        most = Most(most, gone[ALTAR]);
    return most;
}

static void SetSeeThrough(char *piece, int number, int alpha)
{
    char *geometry = PIECE_GEOMETRY(piece), *extra = PIECE_EXTRA(piece);
    unsigned int bit = 1u << (number & 31);
    int before;

    if (!geometry || MATERIAL_COUNT(geometry) <= 0 || number >= MOST_PIECES)
        return;
    before = MATERIAL_ALPHA(MATERIALS(geometry)[0]);
    if (before == 255 && !(EXTRA_FLAGS(extra) & DRAWN_LAST))
        solid[number / 32] |= bit;
    if (before == alpha)
        return;
    SetPieceAlpha(piece, alpha);
    if (!(solid[number / 32] & bit))
        return;
    if (alpha < 255)
        EXTRA_FLAGS(extra) |= DRAWN_LAST;
    else
        EXTRA_FLAGS(extra) &= ~DRAWN_LAST;
    if (EXTRA_SETTINGS(extra))
        SETTINGS_LAYER(EXTRA_SETTINGS(extra)) = alpha < 255 ? LAYER_SEE_THROUGH : LAYER_NORMAL;
}

static int HasRed(char *piece, int red)
{
    char *geometry = PIECE_GEOMETRY(piece);

    return geometry && MATERIAL_COUNT(geometry) > 0 && MATERIAL_RED(MATERIALS(geometry)[0]) == red;
}

static void ShowRoom(char *model)
{
    char *head = model + MODEL_PIECES;
    char *link;
    int number = 0;
    int stage = CURRENT_STAGE;
    int i;

    if (model != shown_model) {
        shown_model = model;
        for (i = 0; i < MOST_PIECES / 32; i++)
            solid[i] = 0;
        for (i = 0; i < WALL_COUNT; i++)
            gone[i] = is_behind[i] = 0;
    }
    if (stage == STAGE_MOLOCH_LAIR)
        FadeLair();
    else if (stage == STAGE_SPIKE_ROOM)
        FadeRoundWall();
    else
        FadeWalls();
    for (link = *(char **)head; link != head; link = *(char **)link, number++) {
        char *piece = link - PIECE_LINK;
        int outer = HasRed(piece, OUTER_RED);
        const Sphere *bounds = PieceBounds(piece);
        float is_gone = stage == STAGE_MOLOCH_LAIR ? HowGoneLair(bounds)
                      : stage == STAGE_SPIKE_ROOM ? HowGoneRound(bounds) : HowGone(bounds);
        int alpha = outer ? 255 * IsAnyGone() : (int)((1.0f - is_gone) * 255.0f);

        if (stage == STAGE_MOLOCH_LAIR && Restored_IsColumnPart(EXTRA_FLAGS(PIECE_EXTRA(piece)) & ~DRAWN_LAST))
            continue;
        if (HasRed(piece, ICE_RED))
            alpha = alpha * ICE_ALPHA / 255;
        if (alpha > 0) {
            if (!outer)
                SetSeeThrough(piece, number, alpha);
            PIECE_FLAGS(piece) |= PIECE_SHOWN;
        } else {
            PIECE_FLAGS(piece) &= ~PIECE_SHOWN;
        }
    }
}

static void DrawOne(char *object)
{
    int stage = CURRENT_STAGE;

    if ((stage == STAGE_FROST_ROOM || stage == STAGE_SPIKE_ROOM || stage == STAGE_MOLOCH_LAIR) &&
        object == BACKGROUND && OBJECT_MODEL(object) && FIGHT_CAMERA)
        ShowRoom(OBJECT_MODEL(object));
    DrawObject(object);
}

void Restored_DrawObjects(void)
{
    ForEachObject(DrawOne, DRAWN_OBJECTS);
}

#define EFFECTS_CAMERA          (*(char *volatile *)0x0069F290)
#define EFFECTS_MATRIX          (*(char *volatile *)0x0064E7D0)
#define EFFECTS                 ((void *)0x0064E7EC)
#define HELD_EFFECTS            ((void *)0x0064E7E8)
#define DrawAllEffects          ((void (*)(void))0x00210C60)
#define DrawEffect              ((void (*)(char *))0x0031D140)
#define DrawHeldEffect          ((void (*)(char *))0x0031CFE0)
#define EFFECT_KIND             0x0059FD90
#define HELD(holder)            (*(char **)((holder) + 0x0C))
#define EFFECT_PLACE(effect)    ((const float *)((effect) + 4 * (18 * *(int *)((effect) + 0x9C) + 45) + 0x30))
#define FIRE_HEIGHT             7.0f
#define SIDE_FIRES              12.0f
#define BOWL_FIRE               -26.0f
#define ICE_MIST(place)         ((place)[2] > -22.5f && (place)[2] < -20.5f && (place)[0] > -0.5f && (place)[0] < 0.5f)

static int IsOnGoneWall(const float *place)
{
    if (place[1] > FIRE_HEIGHT && place[0] > SIDE_FIRES)
        return gone[RIGHT_WALL] > 0.5f;
    if (place[1] > FIRE_HEIGHT && place[0] < -SIDE_FIRES)
        return gone[LEFT_WALL] > 0.5f;
    if (ICE_MIST(place))
        return gone[ALTAR] > 0.5f;
    return place[2] < BOWL_FIRE && gone[BACK_WALL] > 0.5f;
}

static void DrawOneEffect(char *effect)
{
    if (effect && !IsOnGoneWall(EFFECT_PLACE(effect)))
        DrawEffect(effect);
}

static void DrawOneHeldEffect(char *holder)
{
    char *effect = holder ? HELD(holder) : 0;

    if (effect && *(int *)effect == EFFECT_KIND && IsOnGoneWall(EFFECT_PLACE(effect)))
        return;
    DrawHeldEffect(holder);
}

void Restored_DrawEffects(void)
{
    if (CURRENT_STAGE != STAGE_FROST_ROOM) {
        DrawAllEffects();
        return;
    }
    if (EFFECTS_CAMERA) {
        EFFECTS_MATRIX = FrameMatrix(FRAME(EFFECTS_CAMERA));
        ForEachObject(DrawOneEffect, EFFECTS);
        ForEachObject(DrawOneHeldEffect, HELD_EFFECTS);
    }
}
