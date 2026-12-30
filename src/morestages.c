#include "game.h"
#include "restored.h"
#include "shared.h"

void Restored_ClearSongs(void);

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[4];
    int end;
} StageArchive;

#define KEYS(name, file, arena, script) \
    extern StageArchive Restored_##name##Archive; \
    const char Restored_##name##Script[] = script; \
    static ArchiveKey name##_file = { file, &Restored_##name##Archive, 4, 0 }; \
    static ArchiveKey name##_arena = { arena, &Restored_##name##Archive, 1, 0 }; \
    static ArchiveKey name##_mko = { Restored_##name##Script, &Restored_##name##Archive, 3, 0 };
#define FX_KEY(name, fx)        static ArchiveKey name##_fx = { fx, &Restored_##name##Archive, 3, 0 };
#define ANIMS_KEY(name, anims)  static ArchiveKey name##_anims = { anims, &Restored_##name##Archive, 2, 0 };
#define ARCHIVE(name, ...) \
    StageArchive Restored_##name##Archive __attribute__((section(".data"))) = { \
        &name##_file, { 0, 0 }, { { &name##_arena, 0, 0 }, { &name##_mko, 0, 0 }, __VA_ARGS__ }, 0 };

KEYS(LivingForest, "livingforest.ssf", "livingforest.sec", "livingforest.mko")
ARCHIVE(LivingForest, { 0, 0, 0 })

KEYS(Portal, "portal.ssf", "portal.sec", "portal.mko")
FX_KEY(Portal, "portal_fx.mko")
ARCHIVE(Portal, { &Portal_fx, 0, 0 })

KEYS(Fortress, "fortress.ssf", "fortress.sec", "fortress.mko")
FX_KEY(Fortress, "fortress_fx.mko")
ANIMS_KEY(Fortress, "fortress_anims.sec")
ARCHIVE(Fortress, { &Fortress_fx, 0, 0 }, { &Fortress_anims, 0, 0 })

KEYS(DeadPool, "deadpool.ssf", "deadpool.sec", "deadpool.mko")
FX_KEY(DeadPool, "deadpool_fx.mko")
ANIMS_KEY(DeadPool, "deadpool_anims.sec")
ARCHIVE(DeadPool, { &DeadPool_fx, 0, 0 }, { &DeadPool_anims, 0, 0 })

KEYS(LostTomb, "losttomb.ssf", "linkuei_fa.sec", "losttomb.mko")
FX_KEY(LostTomb, "icepalace_arena_fx.mko")
ARCHIVE(LostTomb, { &LostTomb_fx, 0, 0 })

KEYS(YinYang, "yinyang.ssf", "yinyang.sec", "yinyang.mko")
FX_KEY(YinYang, "yinyang_fx.mko")
ANIMS_KEY(YinYang, "yinyang_anims.sec")
ARCHIVE(YinYang, { &YinYang_fx, 0, 0 }, { &YinYang_anims, 0, 0 })

void Restored_InDoorway(void)
{
    const float *spot = (const float *)SCRIPT_ARGS[1];
    float x = spot[0] - 2.0f, z = spot[2] + 9.5f;
    float along = x * 0.96356f + z * 0.2675f, across = z * 0.96356f - x * 0.2675f;

    SCRIPT_RESULT[11] = along > -7.5f && along < 7.5f && across > -3.5f && across < 3.5f &&
                        spot[1] > 0.0f && spot[1] < 15.0f;
}

#define STATES                  4

static int stage_state[STATES];

void Restored_GetStageState(void)
{
    SCRIPT_RESULT[11] = stage_state[SCRIPT_ARGS[1] & (STATES - 1)];
}

void Restored_SetStageState(void)
{
    int i, n = SCRIPT_ARGS[2];

    for (i = 0; i < STATES; i++)
        if (n < 0 || n == i)
            stage_state[i] = SCRIPT_ARGS[1];
    if (n < 0)
        Restored_ClearSongs();
}

#define ENDING_PROCESS          0x7E34
#define ENDING_FRAMES           60.0f
#define RoundOver               ((void (*)(void))0x00141290)
#define PlayEndTune             ((void (*)(void))0x00129BB0)
#define NO_TUNE                 (-1)

void Restored_EndTune(void)
{
    PlayEndTune();
}

static void EndingProcess(void)
{
    int *record, tune, playing;

    WaitFrames(ENDING_FRAMES);
    record = STAGE_RECORD;
    tune = record[END_TUNE];
    playing = STAGE_MUSIC_HANDLE;
    record[END_TUNE] = NO_TUNE;
    STAGE_MUSIC_HANDLE = 0;
    RoundOver();
    WaitFrames(50.0f);
    if (STAGE_RECORD == record) {
        record[END_TUNE] = tune;
        if (!STAGE_MUSIC_HANDLE)
            STAGE_MUSIC_HANDLE = playing;
    }
    for (;;)
        WaitFrames(1000.0f);
}

void Restored_EndRoundLater(void)
{
    KillProcesses(ENDING_PROCESS);
    CreateBigProcess(ENDING_PROCESS, 0x20, EndingProcess, 0, 0);
}

#define BODY(n)                 (*(char **)((n) ? 0x006601A8 : 0x00660160))
#define TREE_WALLS              1.5f
#define SLIDE                   0.05f

void Restored_LeaveTree(void)
{
    static const float trees[2][2] = { { 5.82f, -7.235f }, { -5.275f, 5.869f } };
    int i;

    for (i = 0; i < 4; i++) {
        char *body = BODY(i & 1);
        float *spot = (float *)(body + 0xC0);
        float x, z, away;

        if (!body)
            continue;
        x = spot[0] - trees[i >> 1][0];
        z = spot[2] - trees[i >> 1][1];
        away = __builtin_sqrtf(x * x + z * z);
        if (away > 0.05f && away < TREE_WALLS) {
            spot[0] += x / away * SLIDE;
            spot[2] += z / away * SLIDE;
        }
    }
}

#define PIECES                  60
#define PIECE_GRAVITY           0.003f
#define PIECE_HEIGHT            0.15f
#define PIECE_BOUNCE            0.45f
#define PIECE_FRAMES            600
#define PIECE_PROCESS           0x7E31
#define PIECE_PRIORITY          32
#define ThrowPiece              ((void (*)(GameObject *piece, float *speed))0x001382B0)
#define PIECE_Y(piece)          (*(float *)((char *)(piece) + 0x34))
#define PIECE_SPEED(piece)      ((float *)((char *)(piece) + 0x40))
#define PIECE_SPIN(piece)       ((float *)((char *)(piece) + 0x60))

static SavedObject pieces[PIECES];
static int next_piece;
static float piece_height;

static void Throw(GameObject *piece, float *speed)
{
    if (!piece)
        return;
    ThrowPiece(piece, speed);
    pieces[next_piece].object = piece;
    pieces[next_piece].id = piece->id;
    next_piece = (next_piece + 1) % PIECES;
}

void Restored_ThrowPiece(void)
{
    Throw((GameObject *)SCRIPT_ARGS[1], (float *)SCRIPT_ARGS[2]);
}

static int Slowed(float *speed, float by, float slowest_y)
{
    int i, moving = 0;

    for (i = 0; i < 3; i++) {
        float slowest = i == 1 ? slowest_y : 0.01f;

        speed[i] *= by;
        if (speed[i] < slowest && speed[i] > -slowest)
            speed[i] = 0.0f;
        else
            moving = 1;
    }
    return moving;
}

static void PiecesProcess(void)
{
    int i, frame;

    for (frame = 0; frame < PIECE_FRAMES; frame++) {
        float ground = STAGE_FLOOR_HEIGHT + piece_height;

        for (i = 0; i < PIECES; i++) {
            GameObject *piece = StillValid(&pieces[i]);
            float *speed;

            if (!piece)
                continue;
            speed = PIECE_SPEED(piece);
            if (PIECE_Y(piece) < ground) {
                PIECE_Y(piece) = ground + PIECE_GRAVITY;
                speed[1] = -speed[1];
                Slowed(PIECE_SPIN(piece), 1.0f, 0.01f);
                if (!Slowed(speed, PIECE_BOUNCE, 0.03f)) {
                    PIECE_SPIN(piece)[0] = PIECE_SPIN(piece)[1] = PIECE_SPIN(piece)[2] = 0.0f;
                    pieces[i].object = 0;
                    continue;
                }
            }
            speed[1] -= PIECE_GRAVITY;
        }
        WaitFrames(1.0f);
    }
    for (;;)
        WaitFrames(1000.0f);
}

static void StartPieces(float height)
{
    piece_height = height;
    KillProcesses(PIECE_PROCESS);
    CreateProcess(PIECE_PROCESS, PIECE_PRIORITY, PiecesProcess, 0, 0);
}

#define CUT_PROCESS             0x7E37
#define BODY_PARTS              15
#define HEAD_BONE               14
#define SPARE_BONE              13
#define CUT_GRAVITY             -0.003f
#define CUT_SPIN                0.15f
#define SCRIPT_FIGHTER          (*(Fighter *volatile *)0x0064DFC0)

static Player *cut_player;
static Vector3 cut_speed;
static float cut_spread;

static float Around(float middle, float spread)
{
    return middle + spread * (float)(Random(2001) - 1000) * 0.001f;
}

static void CutProcess(void)
{
    static Vector3 away = { 0.0f, -1000.0f, 0.0f };
    Player *player = cut_player;
    void *body = player->body, *set, *part;
    Vector3 speed;
    int bone;

    PrepareBodyParts(player);
    set = GetBodyPartSet(player, 3, 0x6028);
    for (bone = 0; set && bone < BODY_PARTS; bone++) {
        if (bone == SPARE_BONE) {
            part = DetachBodyPart(body, bone, 1);
            if (part)
                SetPartForce(part, &away);
            continue;
        }
        speed.x = Around(cut_speed.x, cut_spread);
        speed.y = 0.0f;
        speed.z = Around(cut_speed.z, cut_spread);
        part = ThrowBodyPart(body, bone, &speed, set, 0, 0, 0, 1, CUT_GRAVITY, 0.0f, 0.0f);
        HideBodyBone(body, bone, bone == HEAD_BONE);
        if (!part)
            continue;
        speed.x = Around(0.0f, CUT_SPIN);
        speed.y = Around(0.0f, CUT_SPIN);
        speed.z = Around(0.0f, CUT_SPIN);
        SetPartVelocity(part, &speed);
    }
    for (;;)
        WaitFrames(1000.0f);
}

void Restored_CutUp(void)
{
    Player *player = (Player *)SCRIPT_ARGS[1];

    if (player != PLAYER_1 && player != PLAYER_2)
        player = SCRIPT_FIGHTER == PLAYER_1->fighter ? PLAYER_1 : PLAYER_2;
    if (!player->fighter || !player->body)
        return;
    Restored_StopScream();
    cut_player = player;
    cut_speed = *(Vector3 *)SCRIPT_ARGS[2];
    cut_spread = ((float *)SCRIPT_ARGS)[3];
    KillProcesses(CUT_PROCESS);
    CreateBigProcess(CUT_PROCESS, PIECE_PRIORITY, CutProcess, 0, 0);
}

#define STATUE_PROCESS          0x7E35
#define STATUE(n)               (*(char *volatile *)(0x0065E448 + 4 * (n)))
#define STATUE_PIECES           6
#define OBJECT_HIDDEN           4
#define STATUE_FRAMES           120
#define STATUE_FADES            4
#define ProcessExists           ((int (*)(int id))0x0012ED10)
#define PartObject              ((char *(*)(void *model, int part))0x0013B670)
#define SetSeeThrough           ((void (*)(char *object))0x0013FBC0)
#define SetAlpha                ((void (*)(char *object, int alpha))0x001869B0)

static void StatuesProcess(void)
{
    int time[2] = { 0, 0 };
    int n, i;

    for (;;) {
        for (n = 0; n < 2; n++) {
            char *statue = STATUE(n);
            int alpha;

            if (!statue || (statue[0xE] & OBJECT_HIDDEN)) {
                time[n] = 0;
                continue;
            }
            alpha = 255 - (++time[n] - STATUE_FRAMES) * STATUE_FADES;
            if (alpha > 255)
                continue;
            if (alpha <= 0) {
                statue[0xE] |= OBJECT_HIDDEN;
                continue;
            }
            for (i = 1; i <= STATUE_PIECES; i++) {
                char *piece = PartObject(statue, i);

                if (!piece)
                    continue;
                if (alpha == 255)
                    SetSeeThrough(piece);
                SetAlpha(piece, alpha);
            }
        }
        WaitFrames(1.0f);
    }
}

void Restored_DropPieces(void)
{
    StartPieces(PIECE_HEIGHT);
    if (!ProcessExists(STATUE_PROCESS))
        CreateBigProcess(STATUE_PROCESS, PIECE_PRIORITY, StatuesProcess, 0, 0);
}

void Restored_ScrollParts(void)
{
    ((void (*)(int))0x00150B40)(SCRIPT_ARGS[1]);
}

#define STAGE_MODEL             (*(void **)0x006600AC)
#define MakePartObject          ((void (*)(void *model, int part))0x0013BA20)
#define PART_DRAWN              4

static char *PartFlags(int part)
{
    char *object = PartObject(STAGE_MODEL, part), *atomic = object ? *(char **)(object + 0x14) : 0;

    return atomic ? atomic + 2 : 0;
}

static int IsBroken(int part)
{
    char *flags = part >= 99 && part <= 102 ? PartFlags(part & 1 ? 202 : 203) : 0;

    return flags && !(*flags & PART_DRAWN);
}

static void SetPartsDrawn(int drawn)
{
    const int *part = (const int *)SCRIPT_ARGS[1];
    char *flags;

    for (; *part && STAGE_MODEL; part++) {
        MakePartObject(STAGE_MODEL, *part);
        flags = PartFlags(*part);
        if (!flags || (drawn && IsBroken(*part)))
            continue;
        if (drawn)
            *flags |= PART_DRAWN;
        else
            *flags &= ~PART_DRAWN;
    }
}

void Restored_SpinPart(void)
{
    char *part;

    MakePartObject(STAGE_MODEL, SCRIPT_ARGS[1]);
    part = PartObject(STAGE_MODEL, SCRIPT_ARGS[1]);
    if (part) {
        part[8] |= 0x20;
        *(int *)(part + 0x68) = SCRIPT_ARGS[2];
    }
}

void Restored_ShowParts(void)
{
    SetPartsDrawn(1);
}

void Restored_HideParts(void)
{
    SetPartsDrawn(0);
}

#define COLUMNS                 4
#define COLUMN_SHAFT            37
#define COLUMN_SKULL            45
#define COLUMN_PIECE            110
#define COLUMN_PIECES           9
#define SKULL_PIECE             160
#define SKULL_PIECES            6
#define COLUMN_PIECE_HEIGHT     0.3f
#define COLUMN_REACH            1.5f
#define KNOCKED_SPEED           0.07f
#define KNOCKED_FRAMES          6
#define HIT_FRAMES              45
#define SKULL_FALLS             2.34f
#define COLUMN_GRAVITY          0.006f
#define COLUMN_PROCESS          0x7E33
#define CRUMBLE                 ((292 << 16) | 0xFF1F)
#define IN_LOST_TOMB            (CURRENT_STAGE == STAGE_LOST_TOMB)
#define TOMB_FURTHER            1.5f
#define TOMB_SPREAD             2.0f
#define TOMB_WALL               72
#define TurnWallOff             ((void (*)(int wall, int off))0x0019D240)

#define RUBBLE_FRAMES           180
#define RUBBLE_FADES            4
#define SetPartAlpha            ((void (*)(int part, int alpha))0x00150D60)

static float column_fall[COLUMNS], column_speed[COLUMNS];
static short column_time[COLUMNS];
static char column_broken[COLUMNS];

static void DrawPart(int part, int drawn)
{
    char *flags;

    MakePartObject(STAGE_MODEL, part);
    flags = PartFlags(part);
    if (flags)
        *flags = drawn ? *flags | PART_DRAWN : *flags & ~PART_DRAWN;
}

int Restored_IsColumnPart(int part)
{
    if (part >= COLUMN_SHAFT && part < COLUMN_SHAFT + COLUMNS)
        return column_broken[part - COLUMN_SHAFT];
    return (part >= COLUMN_PIECE && part < COLUMN_PIECE + COLUMNS * COLUMN_PIECES) ||
           (part >= COLUMN_SKULL && part < COLUMN_SKULL + COLUMNS && column_broken[part - COLUMN_SKULL]) ||
           (part >= SKULL_PIECE && part < SKULL_PIECE + COLUMNS * SKULL_PIECES);
}

static void FadeRubble(int column, int first, int count)
{
    int i;
    int alpha = 255 - (column_time[column] - RUBBLE_FRAMES) * RUBBLE_FADES;

    if (alpha > 255 || alpha <= -RUBBLE_FADES)
        return;
    for (i = first; i < first + count; i++) {
        char *piece = PartObject(STAGE_MODEL, i);

        if (!piece)
            continue;
        if (alpha == 255)
            SetSeeThrough(piece);
        if (alpha > 0)
            SetPartAlpha(i, alpha);
        else
            DrawPart(i, 0);
    }
}

static void Shatter(int whole, int first, int count, float lower, float x, float z)
{
    float spread = IN_LOST_TOMB ? TOMB_SPREAD : 1.0f;
    int i;

    DrawPart(whole, 0);
    for (i = 0; i < count; i++) {
        char *piece;
        float speed[3], *spin;

        DrawPart(first + i, 1);
        piece = PartObject(STAGE_MODEL, first + i);
        if (!piece)
            continue;
        piece[8] |= 2;
        PIECE_Y(piece) -= lower;
        speed[0] = spread * (*(float *)(piece + 0x30) - x) * (0.09f + 0.012f * (i % 4));
        speed[1] = 0.02f + 0.008f * (i % 3);
        speed[2] = spread * (*(float *)(piece + 0x38) - z) * (0.09f + 0.012f * ((i + 2) % 4));
        Throw((GameObject *)piece, speed);
        spin = PIECE_SPIN(piece);
        spin[0] = 0.03f + 0.01f * (i % 3);
        spin[1] = 0.02f;
        spin[2] = i & 1 ? 0.04f : -0.04f;
        piece[8] |= 0x20;
    }
    StartPieces(COLUMN_PIECE_HEIGHT);
    if (count > 1)
        PlaySound(CRUMBLE);
}

static void BreakColumn(int column, float x, float z)
{
    MakePartObject(STAGE_MODEL, COLUMN_SKULL + column);
    Shatter(COLUMN_SHAFT + column, COLUMN_PIECE + column * COLUMN_PIECES, COLUMN_PIECES, 0.0f, x, z);
    if (IN_LOST_TOMB) {
        Shatter(COLUMN_SKULL + column, SKULL_PIECE + column * SKULL_PIECES, 1, 0.0f, x, z);
        column_fall[column] = SKULL_FALLS;
        TurnWallOff(TOMB_WALL + column, 1);
    }
    ShakeCamera(3, 0.03f);
}

static void ColumnsProcess(void)
{
    static const float at[COLUMNS][2] = { { 4.0f, -4.0f }, { -4.0f, -4.0f }, { -4.0f, 4.0f }, { 4.0f, 4.0f } };
    float before[2][2] = { { 0.0f, 0.0f }, { 0.0f, 0.0f } }, health[2] = { 0.0f, 0.0f };
    float further = IN_LOST_TOMB ? TOMB_FURTHER : 1.0f;
    int hit[2] = { 0, 0 }, knocked[2] = { 0, 0 };
    int i, n;

    for (i = 0; i < COLUMNS * COLUMN_PIECES; i++)
        DrawPart(COLUMN_PIECE + i, 0);
    for (i = 0; i < COLUMNS * SKULL_PIECES; i++)
        DrawPart(SKULL_PIECE + i, 0);
    for (;;) {
        for (n = 0; n < 2; n++) {
            Player *player = n ? PLAYER_2 : PLAYER_1;
            float *spot, x, z;

            if (!player->body)
                continue;
            spot = (float *)((char *)player->body + 0xC0);
            hit[n] = player->health < health[n] ? HIT_FRAMES : hit[n] - 1;
            health[n] = player->health;
            x = spot[0] - before[n][0];
            z = spot[2] - before[n][1];
            before[n][0] = spot[0];
            before[n][1] = spot[2];
            knocked[n] = x * x + z * z > KNOCKED_SPEED * KNOCKED_SPEED ? KNOCKED_FRAMES : knocked[n] - 1;
            if (hit[n] <= 0 || knocked[n] <= 0)
                continue;
            for (i = 0; i < COLUMNS; i++) {
                x = spot[0] - at[i][0] * further;
                z = spot[2] - at[i][1] * further;
                if (column_broken[i] || x * x + z * z > COLUMN_REACH * COLUMN_REACH)
                    continue;
                column_broken[i] = 1;
                BreakColumn(i, at[i][0] * further, at[i][1] * further);
            }
        }
        for (i = 0; i < COLUMNS; i++) {
            float by = column_speed[i] + COLUMN_GRAVITY;
            char *skull;

            if (!column_broken[i])
                continue;
            if (column_time[i] < 1000)
                column_time[i]++;
            FadeRubble(i, COLUMN_PIECE + i * COLUMN_PIECES, COLUMN_PIECES);
            FadeRubble(i, SKULL_PIECE + i * SKULL_PIECES, SKULL_PIECES);
            if (column_fall[i] >= SKULL_FALLS)
                continue;
            column_speed[i] = by;
            if (by > SKULL_FALLS - column_fall[i])
                by = SKULL_FALLS - column_fall[i];
            column_fall[i] = column_fall[i] + by > SKULL_FALLS - 0.0001f ? SKULL_FALLS : column_fall[i] + by;
            skull = PartObject(STAGE_MODEL, COLUMN_SKULL + i);
            if (skull) {
                skull[8] |= 2;
                PIECE_Y(skull) -= by;
            }
            if (column_fall[i] >= SKULL_FALLS)
                Shatter(COLUMN_SKULL + i, SKULL_PIECE + i * SKULL_PIECES, SKULL_PIECES, SKULL_FALLS, at[i][0], at[i][1]);
        }
        WaitFrames(1.0f);
    }
}

void Restored_WatchColumns(void)
{
    int i;

    for (i = 0; i < COLUMNS; i++) {
        column_fall[i] = column_speed[i] = column_broken[i] = column_time[i] = 0;
        if (IN_LOST_TOMB)
            TurnWallOff(TOMB_WALL + i, 0);
    }
    KillProcesses(COLUMN_PROCESS);
    CreateBigProcess(COLUMN_PROCESS, PIECE_PRIORITY, ColumnsProcess, 0, 0);
}
