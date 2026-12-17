/*
 * NEXUS ARENA, Mortal Kombat: Deception's Nexus stage, back in Armageddon.
 *
 * Armageddon's disc still has the stage: art/nexus_arena.ssf, with the arena,
 * its collision and its scripts compiled for Armageddon. Nothing in the exe
 * refers to it any more. What the game needs to load it is the file's table
 * of contents (every .ssf has one in the exe, naming its groups and where
 * they are in the file). This is that table, with the group names
 * Deception's table for the same stage uses (SLUS_208.81, 0x005A5F00).
 *
 * The exe patch points stage table entry 55 (STAGE_NEXUS) at it.
 *
 * ermaccer's MKAHook did this first (MKAHook/stage.c, same four files, same
 * sizes). Credit to him for getting Nexus running in Armageddon.
 */

#include "restored.h"

typedef struct ArchiveKey {
    const char *name;
    const void *archive;        /* the table this key belongs to */
    int kind;                   /* 1 arena, 3 script, 4 the file itself */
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
    ArchiveGroup groups[3];
    int end;
} NexusArchive;

extern NexusArchive Restored_NexusArchive;

static ArchiveKey nexus_file  = { "nexus_arena.ssf",    &Restored_NexusArchive, 4, 0 };
static ArchiveKey nexus_arena = { "nexus_arena.sec",    &Restored_NexusArchive, 1, 0 };
static ArchiveKey nexus_mko   = { "nexus_arena.mko",    &Restored_NexusArchive, 3, 0 };
static ArchiveKey nexus_fx    = { "nexus_arena_fx.mko", &Restored_NexusArchive, 3, 0 };

/* offsets and sizes of the file's three groups, checked by the exe patch */
NexusArchive Restored_NexusArchive = {
    &nexus_file, { 0, 0 },
    {
        { &nexus_arena, 0x000800, 0x1BF400 },
        { &nexus_mko,   0x1C0000, 0x008760 },
        { &nexus_fx,    0x1C8800, 0x000FE0 },
    },
    0
};

const char Restored_NexusScript[] = "nexus_arena.mko";

/* ---- the Nexus hazards (breakable pillars and outer wall) ------------------
 *
 * Knocking the opponent into a pillar or the outer wall puts them in one of the
 * danger zones na_setup_danger_zones made (pillars 0x12C-0x137, wall
 * 0x138-0x143). The zone's script, check_for_pillar_break /
 * check_for_wall_break, reads the zone's number (native 2:214 with 0x30) and
 * gives the victim the stage reaction that runs do_pillar_hit / do_wall_hit.
 *
 * Those two expect the zone's number in their local 8, and test it first: out
 * of range, they fade out and put both fighters back in the middle. Nothing in
 * Armageddon ever fills that local (the stage's other scripts don't use one),
 * so it is always 0 and the hazard always ends in that reset. So: remember the
 * last zone the Nexus script read, and hand it to do_pillar_hit / do_wall_hit
 * when they start (their first command is native 3:542 at line 0x288 / 0x3D5).
 */

#define SCRIPT_STATE        (*(volatile unsigned int *)0x0064E80C)   /* $gp - 0x58E4 */
#define SCRIPT_COMMAND      (*(volatile unsigned int *)0x0064E808)   /* $gp - 0x58E8 */
#define STATE_SCRIPT        0x08    /* the script being run */
#define STATE_LINE          0x14    /* the command's source line */
#define STATE_RESULT        0x2C    /* register 0: a native's result */
#define STATE_FRAME         0x1A8   /* the running function's frame (its locals) */
#define SCRIPT_FUNCTIONS    80      /* function count, from the header */
#define SCRIPT_CODE_SIZE    96

#define FighterQuery        ((void (*)(void))0x00237D60)    /* native 2:214 */
#define GetFighter          ((void (*)(void))0x00232D10)    /* native 3:542 */
#define QUERY_DANGER_ZONE   0x30

#define PILLAR_ZONES        0x12C
#define WALL_ZONES          0x138
#define ZONES_END           0x144
#define DO_PILLAR_HIT_LINE  0x288
#define DO_WALL_HIT_LINE    0x3D5

static int last_pillar_zone = PILLAR_ZONES;
static int last_wall_zone = WALL_ZONES;

static int running_nexus_script(unsigned int state)
{
    unsigned int script = *(volatile unsigned int *)(state + STATE_SCRIPT);
    return *(volatile int *)(script + SCRIPT_FUNCTIONS) == 15 &&
           *(volatile int *)(script + SCRIPT_CODE_SIZE) == 0x6CC0;    /* nexus_arena.mko */
}

/* native 2:214 (in the native table instead of the game's) */
void Restored_FighterQuery(void)
{
    unsigned int state = SCRIPT_STATE;
    int query = *(volatile int *)(SCRIPT_COMMAND + 4);

    FighterQuery();
    if (query == QUERY_DANGER_ZONE && running_nexus_script(state)) {
        int zone = (int)*(volatile float *)(state + STATE_RESULT);
        if (zone >= PILLAR_ZONES && zone < WALL_ZONES)
            last_pillar_zone = zone;
        else if (zone >= WALL_ZONES && zone < ZONES_END)
            last_wall_zone = zone;
    }
}

/* native 3:542 (in the native table instead of the game's) */
void Restored_GetFighter(void)
{
    unsigned int state = SCRIPT_STATE;

    GetFighter();
    if (running_nexus_script(state)) {
        unsigned int line = *(volatile unsigned int *)(state + STATE_LINE);
        volatile int *locals = *(volatile int **)(state + STATE_FRAME);
        if (line == DO_PILLAR_HIT_LINE)
            locals[8] = last_pillar_zone;
        else if (line == DO_WALL_HIT_LINE)
            locals[8] = last_wall_zone;
    }
}

/* ---- the hazards' sounds ----------------------------------------------------
 *
 * Deception's do_wall_hit / do_pillar_hit play two sounds Armageddon's copy of
 * the script lost: the victim's scream as they go through (the fighter voice
 * slot after the stage animation, native 3:191), and the crumble of the wall
 * or pillar (bg_nexus's sound, with the camera shake, native 1:82). Both are
 * played here, around those two natives, at the same commands.
 *
 * Deception's scream is its voice slot 0x5B: the fighter's short scream,
 * recorded with its fade, played out in full. Armageddon's voice banks have
 * only the long fall scream (0x4D, 7 s at full voice), so
 * the build makes each fighter's into one with Deception's fade
 * in the recording, a sound of the Nexus stage bank; Restored_NexusScreams
 * gives each fighter voice its sound, played like the crumble.
 */

#define StageAnimation      ((void (*)(void))0x002353F0)    /* native 3:191 */
#define CameraShake         ((void (*)(void))0x0023CDF0)    /* native 1:82 */
#define PlaySound           ((int (*)(int id))0x0012BF10)

#define NEXUS_CRUMBLE       ((292 << 16) | 0xFF10)          /* src/music.c */
#define NEXUS_SCREAM        ((292 << 16) | 0xFE00)          /* | the bank's local: src/music.c */
#define WALL_SCREAM_LINE    0x420
#define PILLAR_SCREAM_LINE  0x2CE
#define WALL_CRUMBLE_LINE   0x434
#define PILLAR_CRUMBLE_LINE 0x2DF

#define SCRIPT_FIGHTER      (*(volatile int *)0x0064DFC0)   /* $gp - 0x6130 */
#define FIGHTER_1           (*(volatile int *)0x0066015C)
#define FIGHTER_2           (*(volatile int *)0x006601A4)
#define FIGHTER_1_VOICE     (*(volatile unsigned char *)0x0059F324)
#define FIGHTER_2_VOICE     (*(volatile unsigned char *)0x0059F334)
#define VOICES              63

/* written by the exe patch: the scream's local in the Nexus stage bank, by fighter voice */
int Restored_NexusScreams[VOICES] __attribute__((section(".data"))) = { 0 };

static unsigned int nexus_line(unsigned int state)
{
    return running_nexus_script(state) ? *(volatile unsigned int *)(state + STATE_LINE) : 0;
}

/* native 3:191 (in the native table instead of the game's) */
void Restored_StageAnimation(void)
{
    unsigned int line = nexus_line(SCRIPT_STATE);
    int fighter = SCRIPT_FIGHTER;
    unsigned int voice;

    StageAnimation();
    if (line != WALL_SCREAM_LINE && line != PILLAR_SCREAM_LINE)
        return;
    if (fighter == FIGHTER_1)
        voice = FIGHTER_1_VOICE;
    else if (fighter == FIGHTER_2)
        voice = FIGHTER_2_VOICE;
    else
        return;
    if (voice < VOICES && Restored_NexusScreams[voice])
        PlaySound(NEXUS_SCREAM | Restored_NexusScreams[voice]);
}

/* native 1:82 (in the native table instead of the game's) */
void Restored_CameraShake(void)
{
    unsigned int line = nexus_line(SCRIPT_STATE);

    if (line == WALL_CRUMBLE_LINE || line == PILLAR_CRUMBLE_LINE)
        PlaySound(NEXUS_CRUMBLE);
    CameraShake();
}
