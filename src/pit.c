/*
 * The Pit, Mortal Kombat: Deception's stage, in Armageddon.
 *
 * Armageddon never had it, so the build takes thepit.ssf out
 * of Deception's MKDA.PAK and converts it (arena, collision, animations and
 * both scripts) and the PAK build adds it as art/thepit.ssf.
 *
 * Like Nexus (nexus.c) it needs a table of contents in the exe naming its
 * groups and where they are. The exe patch points stage table entry 54
 * (STAGE_PIT, was the unused kart_test_derby) at it, and fills in the groups'
 * offsets and sizes from the built file.
 */

#include "restored.h"

typedef struct ArchiveKey {
    const char *name;
    const void *archive;        /* the table this key belongs to */
    int kind;                   /* 1 arena, 2 animations, 3 script, 4 the file itself */
    int unused;
} ArchiveKey;

typedef struct {
    const ArchiveKey *key;
    unsigned int offset;
    unsigned int size;
} ArchiveGroup;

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

/* offsets and sizes filled in by the exe patch from the built thepit.ssf */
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

/* ---- keeping fighters inside ---------------------------------------------- */
/*
 * The Pit's walls are Deception's octagon and they stop you walking into
 * them, but Armageddon's wall slide (0x00191C50 / 0x00192700) can spit a
 * fighter out where two wall pieces meet: the end of one and the face of the
 * next both push, and when someone's pushing you into that spot the slide
 * puts you past the wall (seen frame by frame: 12.2 -> 12.8 through a wall at
 * 12.5). Every cut of the octagon has those joins somewhere, so instead, every
 * frame of a fight here, nobody gets past Deception's walls: a fighter who's
 * gone over gets put back on the inside, in the air too, so a jump just ends
 * at the wall. The death trap knocks its victim off the edge on purpose, and
 * the frame it starts the fight flags get 0x10 (before the victim even
 * moves), so from then on everyone's left alone.
 */
#define CURRENT_STAGE       (*(volatile int *)0x00660094)
#define FIGHT_FLAGS         (*(volatile unsigned char *)0x00660080)
#define DEATH_TRAP          0x10        /* set the frame a stage trap starts */
#define STAGE_KILL          0x20
#define PLAYER_BODY(n)      (*(char **)((n) ? 0x006601A8 : 0x00660160))  /* Player.body, +0x34 */
#define BODY_X(body)        (*(float *)((body) + 0xC0))
#define BODY_Z(body)        (*(float *)((body) + 0xC8))
#define FIGHTER_RADIUS      0.6f        /* where the walls stop you walking */

/* Deception's THEPIT_COLLISION walls (x, z), going round with the inside on the right */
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
    for (pass = 0; pass < 2; pass++)            /* twice, for corners */
        for (i = 0; i < 8; i++) {
            ax = pit_walls[i][0];
            az = pit_walls[i][1];
            dx = pit_walls[(i + 1) & 7][0] - ax;
            dz = pit_walls[(i + 1) & 7][1] - az;
            length = SquareRoot(dx * dx + dz * dz);
            nx = dz / length;                   /* the inside of this wall */
            nz = -dx / length;
            inside = (BODY_X(body) - ax) * nx + (BODY_Z(body) - az) * nz;
            if (inside < FIGHTER_RADIUS) {
                BODY_X(body) += nx * (FIGHTER_RADIUS - inside);
                BODY_Z(body) += nz * (FIGHTER_RADIUS - inside);
            }
        }
}

/* every frame of a fight (from the round timer hook) */
void Restored_PitKeepFightersIn(void)
{
    if (CURRENT_STAGE != STAGE_PIT || (FIGHT_FLAGS & (DEATH_TRAP | STAGE_KILL)))
        return;
    KeepInside(PLAYER_BODY(0));
    KeepInside(PLAYER_BODY(1));
}

/* ---- the fade after a death trap ------------------------------------------ */
/*
 * The death trap's script fades to black at the end (added when it's
 * converted, the body on the spikes twitches forever otherwise). Fine in a normal
 * fight, the round restart fades back in. In Endurance though it came too soon:
 * the screen went black right as the "defeated" count and koins came up, and
 * the style names stayed drawn on top of it. Every other stage just lets
 * Endurance do the fade (endurance_swap.c, takes the HUD down with it), so
 * here too. Native 1:146 (0x0023C700) is the script's fade, its frames and
 * sound flag are the 1st and 2nd arguments (gp-0x58E8 +4 / +8).
 */
#define SCRIPT_ARGUMENTS    (*(int **)0x0064E808)
#define ScriptFade          ((void (*)(int frames, int sound))0x001844A0)
#define ENDURANCE_MODE      0x12
#ifndef GetGameMode
#define GetGameMode         ((int (*)(void))0x00185CB0)
#endif

void Restored_ScriptFade(void)
{
    int *arguments = SCRIPT_ARGUMENTS;

    if (CURRENT_STAGE == STAGE_PIT && GetGameMode() == ENDURANCE_MODE &&
        (FIGHT_FLAGS & (DEATH_TRAP | STAGE_KILL)))
        return;
    ScriptFade(arguments[1], arguments[2]);
}
