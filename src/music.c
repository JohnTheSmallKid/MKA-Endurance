#include "game.h"
#include "restored.h"

#define SoundRequest            ((int (*)(int *request))0x0012C440)
#define REQUEST_ID              0
#define REQUEST_VOLUME(request) (((float *)(request))[1])
#define REQUEST_LOCAL           5

#define JUKEBOX_BANK            5
#define NEXUS_MUSIC_FIRST       0xFF00
#define NEXUS_MUSIC_COUNT       4
#define TEMPLATE_ID             0x00052562

#define PIT_MUSIC_COUNT         4
#define FROST_MUSIC_COUNT       4
#define FROST_MUSIC_FIRST       (NEXUS_MUSIC_COUNT + PIT_MUSIC_COUNT)
#define COURTYARD_MUSIC_COUNT   4
#define KUATAN_MUSIC_COUNT      4
#define ALLIANCE_MUSIC_COUNT    12
#define MORE_MUSIC_COUNT        32
#define STAGE_MUSIC_COUNT       (FROST_MUSIC_FIRST + FROST_MUSIC_COUNT + COURTYARD_MUSIC_COUNT + KUATAN_MUSIC_COUNT + \
                                 ALLIANCE_MUSIC_COUNT + MORE_MUSIC_COUNT)

static const float stage_music_volume[STAGE_MUSIC_COUNT / 4] = { 1.0f, 1.0f, 1.2f, 1.0f, 1.0f, 1.17f, 0.9f, 1.1f,
                                                                   1.0f, 1.0f, 1.15f, 1.0f, 1.05f, 0.95f, 0.95f, 0.95f };

int Restored_StageMusicLocals[STAGE_MUSIC_COUNT] __attribute__((section(".data"))) = { 0 };

#define NEXUS_BANK              292
#define NEXUS_SOUND_FIRST       0xFF10
#define NEXUS_SOUND_COUNT       22
static const unsigned short stage_templates[NEXUS_SOUND_COUNT] = {
    0x013D, 0x0199, 0x013D, 0x013D, 0x013D, 0x013D, 0x013D, 0x0199, 0x013D, 0x013D, 0x013D, 0x013D, 0x013D, 0x013D,
    0x013D, 0x013D, 0x013D, 0x013D, 0x013D, 0x013D, 0x013D, 0x013D
};

#define KUATAN_LAVA_FIRST       3
static const float lava_volume[NEXUS_SOUND_COUNT - KUATAN_LAVA_FIRST] = {
    0.3f, 0.15f, 0.4f, 0.3f, 0.5f, 0.48f, 0.55f, 0.2f, 0.45f, 0.4f, 0.45f,
    0.4f, 0.5f, 0.5f, 0.5f, 0.6f, 0.5f, 0.5f, 0.6f
};

int Restored_NexusStageLocals[NEXUS_SOUND_COUNT] __attribute__((section(".data"))) = { 0 };

#define KHAMELEON_BANK          296
#define KHAMELEON_SOUND_FIRST   0xFF20
#define KHAMELEON_SOUND_COUNT   7
#define KHAMELEON_TEMPLATE      996

int Restored_KhameleonSoundLocals[KHAMELEON_SOUND_COUNT] __attribute__((section(".data"))) = { 0 };

#define NEXUS_SCREAMS           0xFE00
#define SCREAM_TEMPLATE         (0x14E7 + 0x4D)

#define ENDINGS_BANK            0xA
#define KHAMELEON_ENDING        0xFF30
#define KHAMELEON_ENDING_LOCAL  73
#define ENDING_TEMPLATE         0x000A24A9

#define AMBIENCE_ID             ((NEXUS_BANK << 16) | (NEXUS_SOUND_FIRST + 1))
#define AMBIENCE_HANDLE         (*(volatile int *)0x0064DF10)
#define StartSound              ((int (*)(int a, int b, int c, int d, int e))0x00315C70)
#define LATE_AMBIENCE_PROCESS   0x7E06
#define LATE_AMBIENCE_PRIORITY  32
#define LATE_AMBIENCE_FRAMES    300.0f

#define ANNOUNCER_BANK          8
#define MONSTER_LINE_FIRST      0xFF40
#define MONSTER_LINE_COUNT      3
#define MONSTER_TEMPLATE        0x00080055

int Restored_MonsterLineLocals[MONSTER_LINE_COUNT] __attribute__((section(".data"))) = { 0 };

#define KLASSIC_VOLUME          1.45f

static int starting_ambience;
int Restored_SoundRequest(int *request);

static void LateAmbienceProcess(void)
{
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
    int result, template_id, local, klassic = Restored_KlassicSound(id);

    if (klassic >= 0) {
        template_id = TEMPLATE_ID;
        local = klassic;
    } else if ((id >> 16) == JUKEBOX_BANK && n < STAGE_MUSIC_COUNT) {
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
    } else if ((id >> 16) == ANNOUNCER_BANK &&
               (n = (unsigned int)(id & 0xFFFF) - MONSTER_LINE_FIRST) < MONSTER_LINE_COUNT) {
        template_id = MONSTER_TEMPLATE;
        local = Restored_MonsterLineLocals[n];
    } else {
        return SoundRequest(request);
    }

    request[REQUEST_ID] = template_id;
    result = SoundRequest(request);
    request[REQUEST_ID] = id;
    if (result) {
        request[REQUEST_LOCAL] = local;
        if (id >= ((NEXUS_BANK << 16) | (NEXUS_SOUND_FIRST + KUATAN_LAVA_FIRST)) &&
            id < ((NEXUS_BANK << 16) | (NEXUS_SOUND_FIRST + NEXUS_SOUND_COUNT)))
            REQUEST_VOLUME(request) *= lava_volume[id - ((NEXUS_BANK << 16) | (NEXUS_SOUND_FIRST + KUATAN_LAVA_FIRST))];
        if (klassic >= 0 || ((id >> 16) == JUKEBOX_BANK && n < STAGE_MUSIC_COUNT)) {
            REQUEST_VOLUME(request) *= klassic >= 0 ? KLASSIC_VOLUME : stage_music_volume[n / 4];
            if (REQUEST_VOLUME(request) > 1.0f)
                REQUEST_VOLUME(request) = 1.0f;
        }
    }
    return result;
}
