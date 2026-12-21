/*
 * New sounds: Nexus Arena's music and stage sounds, Khameleon's special
 * move sounds and her ending narration.
 *
 * The game plays a sound by id, (bank << 16) | an index into its sound
 * table (0x005C0D20), and that table's word has the bank's local sound
 * number. The table can't grow, so the new sounds use ids past its end.
 * Every sound request (0x0012C440, 27 calls) comes through
 * Restored_SoundRequest. For one of the new ids it asks the game for an
 * existing sound of the same kind (same bank, volume, category and all
 * that), then swaps in the new sound's local number.
 *
 * Nexus's music is Deception's music_tune_8. It's added to
 * shell_jukebox (bank 5) and the stage's descriptor
 * plays ids 0x5FF00 and up. Falling Cliffs' round 1 music is the template.
 */

#include "restored.h"

/* the game's process calls, same as game.h's */
typedef struct Process {
    void (**functions)(struct Process *self);
} Process;
#define CURRENT_PROCESS         (*(Process **)0x0064DF54)
#define PROCESS_SLEEP_TIME      (*(volatile float *)0x0064DF58)
#define CreateProcess           ((void *(*)(int id, int priority, void (*function)(void), int data_size, void *data))0x0012DDA0)
#define KillProcesses           ((void (*)(int id))0x0012EDC0)

static void WaitFrames(float frames)
{
    Process *process = CURRENT_PROCESS;
    PROCESS_SLEEP_TIME = frames;
    process->functions[5](process);
}

#define SoundRequest            ((int (*)(int *request))0x0012C440)
#define REQUEST_ID              0       /* the sound id */
#define REQUEST_LOCAL           5       /* filled in: the bank's local sound number */

#define JUKEBOX_BANK            5
#define NEXUS_MUSIC_FIRST       0xFF00
#define NEXUS_MUSIC_COUNT       4
#define TEMPLATE_ID             0x00052562  /* Falling Cliffs, round 1 */

/* the Pit's music (Deception's music_tune_pit) right after Nexus's: 0xFF04.. */
#define PIT_MUSIC_COUNT         4
#define STAGE_MUSIC_COUNT       (NEXUS_MUSIC_COUNT + PIT_MUSIC_COUNT)

/* filled in by the exe patch, Nexus's 4 then the Pit's 4 */
int Restored_StageMusicLocals[STAGE_MUSIC_COUNT] __attribute__((section(".data"))) = { 0 };

/*
 * Nexus's stage sounds, Deception's bg_nexus. They're added
 * to kq_fx_ch1_temple5, a Konquest bank (292) that the stage's
 * descriptor names as its stage bank (+60). Local 0 is the crumble
 * (nexus.c plays it), 1 the ambient loop (descriptor +80). Templates are
 * Falling Cliffs' cliff crumble and Sky Temple's ambient loop.
 */
#define NEXUS_BANK              292
#define NEXUS_SOUND_FIRST       0xFF10
/* and the Pit's impale (Deception's chess_bg_the_pit) as 0xFF12, the Pit names
   the same bank as its stage bank. Its template is the crumble's too */
#define NEXUS_SOUND_COUNT       3
static const unsigned short stage_templates[NEXUS_SOUND_COUNT] = { 0x013D, 0x0199, 0x013D };

/* filled in by the exe patch */
int Restored_NexusStageLocals[NEXUS_SOUND_COUNT] __attribute__((section(".data"))) = { 0, 0, 0 };

/*
 * Khameleon's special move sounds, the Wii's c_khameleon (its sound table
 * 999-1005, the PS2's doesn't have them). They're added to
 * kq_fx_ch7_dungeon3, a Konquest bank (296) her player data names as her
 * voice bank. Her scripts get the ids
 * 296 << 16 | 0xFF20 + n, n being the Wii entry minus 999. The template is
 * entry 996, another character's special move sound.
 */
#define KHAMELEON_BANK          296
#define KHAMELEON_SOUND_FIRST   0xFF20
#define KHAMELEON_SOUND_COUNT   7
#define KHAMELEON_TEMPLATE      996

/* filled in by the exe patch */
int Restored_KhameleonSoundLocals[KHAMELEON_SOUND_COUNT] __attribute__((section(".data"))) = { 0 };

/*
 * The Nexus death trap screams (nexus.c). Each fighter's fall scream with
 * Deception's fade, added to the same stage bank. The
 * id has the local right in it, NEXUS_SCREAMS | local. The template is the
 * game's own fall scream in Scorpion's voice (slot 0x4D of his voices) so
 * they play like voice sounds do.
 */
#define NEXUS_SCREAMS           0xFE00
#define SCREAM_TEMPLATE         (0x14E7 + 0x4D)

/*
 * Khameleon's ending narration, the Wii's music_endings local 73.
 * It's added as the same local here, and her ending
 * table plays KHAMELEON_ENDING. The template is
 * Chameleon's ending, the same kind of stream in the same bank.
 */
#define ENDINGS_BANK            0xA
#define KHAMELEON_ENDING        0xFF30
#define KHAMELEON_ENDING_LOCAL  73
#define ENDING_TEMPLATE         0x000A24A9

/*
 * Nexus's ambient loop is 1.3 MB that gets loaded off the disc when it's
 * played. Round start (0x00129DF0) plays it with the music right as the
 * announcer says ROUND 1 FIGHT, so the announcer waits on the disc. Other
 * stages' loops are tiny so they never had that problem.
 *
 * So when round start asks for it, say no and start it ourselves a few
 * seconds in, the same way round start does. Later rounds see it playing
 * and leave it alone.
 */
#define AMBIENCE_ID             ((NEXUS_BANK << 16) | (NEXUS_SOUND_FIRST + 1))
#define AMBIENCE_HANDLE         (*(volatile int *)0x0064DF10)   /* gp-0x61E0 */
#define CURRENT_STAGE           (*(volatile int *)0x00660094)
#define SoundStillPlaying       ((int (*)(int handle))0x00315A70)
#define StartSound              ((int (*)(int a, int b, int c, int d, int e))0x00315C70)
#define LATE_AMBIENCE_PROCESS   0x7E06      /* game never uses this id */
#define LATE_AMBIENCE_PRIORITY  32
#define LATE_AMBIENCE_FRAMES    300.0f      /* ROUND 1 FIGHT is done by then */

static int starting_ambience;
int Restored_SoundRequest(int *request);

static void LateAmbienceProcess(void)
{
    /* round start's request, its defaults are at 0x005F7320 */
    int request[14] = { 0, 0x3F800000, 0, 0x3F800000, 0, 0, 0, 1, 0, 0, 0, 1, -1, 1 };

    WaitFrames(LATE_AMBIENCE_FRAMES);
    if (CURRENT_STAGE == STAGE_NEXUS &&
        !(AMBIENCE_HANDLE && SoundStillPlaying(AMBIENCE_HANDLE))) {
        request[0] = AMBIENCE_ID;
        starting_ambience = 1;
        if (Restored_SoundRequest(request))
            AMBIENCE_HANDLE = StartSound(request[10], request[5], request[12], request[11], request[13]);
        starting_ambience = 0;
    }
    for (;;)
        WaitFrames(1000.0f);
}

int Restored_SoundRequest(int *request)
{
    int id = request[REQUEST_ID];
    unsigned int n = (unsigned int)(id & 0xFFFF) - NEXUS_MUSIC_FIRST;
    int result, template_id, local;

    if ((id >> 16) == JUKEBOX_BANK && n < STAGE_MUSIC_COUNT) {
        template_id = TEMPLATE_ID;
        local = Restored_StageMusicLocals[n];
    } else if (id == AMBIENCE_ID && !starting_ambience) {
        KillProcesses(LATE_AMBIENCE_PROCESS);
        CreateProcess(LATE_AMBIENCE_PROCESS, LATE_AMBIENCE_PRIORITY, LateAmbienceProcess, 0, 0);
        return 0;
    } else if ((id >> 16) == NEXUS_BANK &&
               (n = (unsigned int)(id & 0xFFFF) - NEXUS_SOUND_FIRST) < NEXUS_SOUND_COUNT) {
        template_id = (NEXUS_BANK << 16) | stage_templates[n];
        local = Restored_NexusStageLocals[n];
    } else if ((id >> 16) == NEXUS_BANK && (id & 0xFF00) == NEXUS_SCREAMS) {
        template_id = (NEXUS_BANK << 16) | SCREAM_TEMPLATE;
        local = id & 0xFF;
    } else if ((id >> 16) == KHAMELEON_BANK &&
               (n = (unsigned int)(id & 0xFFFF) - KHAMELEON_SOUND_FIRST) < KHAMELEON_SOUND_COUNT) {
        template_id = (KHAMELEON_BANK << 16) | KHAMELEON_TEMPLATE;
        local = Restored_KhameleonSoundLocals[n];
    } else if ((id >> 16) == ENDINGS_BANK && (id & 0xFFFF) == KHAMELEON_ENDING) {
        template_id = ENDING_TEMPLATE;
        local = KHAMELEON_ENDING_LOCAL;
    } else {
        return SoundRequest(request);
    }

    request[REQUEST_ID] = template_id;
    result = SoundRequest(request);
    request[REQUEST_ID] = id;
    if (result)
        request[REQUEST_LOCAL] = local;
    return result;
}
