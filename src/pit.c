#include "restored.h"

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[4];
    int end;
} PitArchive;

extern PitArchive Restored_PitArchive;

static ArchiveKey pit_file  = { "thepit.ssf",       &Restored_PitArchive, 4, 0 };
static ArchiveKey pit_arena = { "thepit.sec",       &Restored_PitArchive, 1, 0 };
static ArchiveKey pit_mko   = { "thepit.mko",       &Restored_PitArchive, 3, 0 };
static ArchiveKey pit_fx    = { "thepit_fx.mko",    &Restored_PitArchive, 3, 0 };
static ArchiveKey pit_anims = { "thepit_anims.sec", &Restored_PitArchive, 2, 0 };

PitArchive Restored_PitArchive __attribute__((section(".data"))) = {
    &pit_file, { 0, 0 },
    {
        { &pit_arena, 0, 0 },
        { &pit_mko,   0, 0 },
        { &pit_fx,    0, 0 },
        { &pit_anims, 0, 0 },
    },
    0
};

const char Restored_PitScript[] = "thepit.mko";

#define FIGHT_FLAGS         (*(volatile unsigned char *)0x00660080)
#define DEATH_TRAP          0x10
#define STAGE_KILL          0x20
#define PLAYER_BODY(n)      (*(char **)((n) ? 0x006601A8 : 0x00660160))
#define BODY_X(body)        (*(float *)((body) + 0xC0))
#define BODY_Z(body)        (*(float *)((body) + 0xC8))
#define FIGHTER_RADIUS      0.6f

static const float pit_walls[8][2] = {
    { 11.119f, -6.333f }, { 6.407f, -11.200f }, { -6.407f, -11.201f }, { -11.118f, -6.444f },
    { -11.118f, 6.348f }, { -6.596f, 11.122f }, { 6.307f, 11.122f }, { 11.119f, 6.505f },
};

static float SquareRoot(float x)
{
    float r;

    __asm__("sqrt.s %0, %1" : "=f"(r) : "f"(x));
    return r;
}

static void KeepInside(char *body)
{
    int pass, i;
    float ax, az, dx, dz, length, nx, nz, inside;

    if (!body)
        return;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < 8; i++) {
            ax = pit_walls[i][0];
            az = pit_walls[i][1];
            dx = pit_walls[(i + 1) & 7][0] - ax;
            dz = pit_walls[(i + 1) & 7][1] - az;
            length = SquareRoot(dx * dx + dz * dz);
            nx = dz / length;
            nz = -dx / length;
            inside = (BODY_X(body) - ax) * nx + (BODY_Z(body) - az) * nz;
            if (inside < FIGHTER_RADIUS) {
                BODY_X(body) += nx * (FIGHTER_RADIUS - inside);
                BODY_Z(body) += nz * (FIGHTER_RADIUS - inside);
            }
        }
}

void Restored_PitKeepFightersIn(void)
{
    if (CURRENT_STAGE != STAGE_PIT || (FIGHT_FLAGS & (DEATH_TRAP | STAGE_KILL)))
        return;
    KeepInside(PLAYER_BODY(0));
    KeepInside(PLAYER_BODY(1));
}

#define SCRIPT_ARGUMENTS    (*(int **)0x0064E808)
#define ScriptFade          ((void (*)(int frames, int sound))0x001844A0)
#define ENDURANCE_MODE      0x12
#ifndef GetGameMode
#endif

void Restored_ScriptFade(void)
{
    int *arguments = SCRIPT_ARGUMENTS;

    if (CURRENT_STAGE == STAGE_PIT && GetGameMode() == ENDURANCE_MODE &&
        (FIGHT_FLAGS & (DEATH_TRAP | STAGE_KILL)))
        return;
    ScriptFade(arguments[1], arguments[2]);
}
