#include "restored.h"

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

#define SCRIPT_STATE        (*(volatile unsigned int *)0x0064E80C)
#define SCRIPT_COMMAND      (*(volatile unsigned int *)0x0064E808)
#define STATE_SCRIPT        0x08
#define STATE_LINE          0x14
#define STATE_RESULT        0x2C
#define STATE_FRAME         0x1A8
#define SCRIPT_FUNCTIONS    80
#define SCRIPT_CODE_SIZE    96

#define FighterQuery        ((void (*)(void))0x00237D60)
#define GetFighter          ((void (*)(void))0x00232D10)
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
           *(volatile int *)(script + SCRIPT_CODE_SIZE) == 0x6CC0;
}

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

#define StageAnimation      ((void (*)(void))0x002353F0)
#define CameraShake         ((void (*)(void))0x0023CDF0)
#define PlaySound           ((int (*)(int id))0x0012BF10)
#define StopSound           ((void (*)(int playing))0x00315BD0)
#define SCRIPT_ANSWER       ((*(int **)0x0064E80C)[11])

#define NEXUS_CRUMBLE       ((292 << 16) | 0xFF10)
#define NEXUS_SCREAM        ((292 << 16) | 0xFE00)
#define WALL_SCREAM_LINE    0x420
#define PILLAR_SCREAM_LINE  0x2CE
#define WALL_CRUMBLE_LINE   0x434
#define PILLAR_CRUMBLE_LINE 0x2DF

#define SCRIPT_FIGHTER      (*(volatile int *)0x0064DFC0)
#define FIGHTER_1           (*(volatile int *)0x0066015C)
#define FIGHTER_2           (*(volatile int *)0x006601A4)
#define FIGHTER_1_VOICE     (*(volatile unsigned char *)0x0059F324)
#define FIGHTER_2_VOICE     (*(volatile unsigned char *)0x0059F334)
#define VOICES              63

int Restored_NexusScreams[VOICES] __attribute__((section(".data"))) = { 0 };

static unsigned int nexus_line(unsigned int state)
{
    return running_nexus_script(state) ? *(volatile unsigned int *)(state + STATE_LINE) : 0;
}

static int last_scream;

int Restored_Scream(int fighter)
{
    unsigned int voice;

    if (fighter == FIGHTER_1)
        voice = FIGHTER_1_VOICE;
    else if (fighter == FIGHTER_2)
        voice = FIGHTER_2_VOICE;
    else
        return 0;
    if (voice >= VOICES || !Restored_NexusScreams[voice])
        return 0;
    return last_scream = PlaySound(NEXUS_SCREAM | Restored_NexusScreams[voice]);
}

void Restored_StopScream(void)
{
    if (last_scream)
        StopSound(last_scream);
    last_scream = 0;
}

#define ScriptVoice         ((void (*)(void))0x00235990)
#define IN_TRAP             (*(volatile unsigned char *)0x00660080 & 0x30)
#define ROUND_NUMBER        (*(volatile int *)0x006602CC)

void Restored_ScriptVoice(void)
{
    if (IN_TRAP && (CURRENT_STAGE == STAGE_PIT || CURRENT_STAGE >= STAGE_COURTYARD))
        Restored_StopScream();
    ScriptVoice();
    if (IN_TRAP)
        last_scream = SCRIPT_ANSWER;
}

void Restored_EndScreams(void)
{
    static int round;

    if (ROUND_NUMBER != round) {
        round = ROUND_NUMBER;
        Restored_StopScream();
    }
}

void Restored_TrapScream(void)
{
    SCRIPT_ANSWER = Restored_Scream(SCRIPT_FIGHTER);
}

void Restored_StageAnimation(void)
{
    unsigned int line = nexus_line(SCRIPT_STATE);
    int fighter = SCRIPT_FIGHTER;

    StageAnimation();
    if (line == WALL_SCREAM_LINE || line == PILLAR_SCREAM_LINE)
        Restored_Scream(fighter);
}

void Restored_CameraShake(void)
{
    unsigned int line = nexus_line(SCRIPT_STATE);

    if (line == WALL_CRUMBLE_LINE || line == PILLAR_CRUMBLE_LINE)
        PlaySound(NEXUS_CRUMBLE);
    CameraShake();
}
