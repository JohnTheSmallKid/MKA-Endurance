#include "game.h"
#include "restored.h"

#define STAGE_RECORD            (*(int *volatile *)0x0066008C)
#define ROUND_ONE_TUNE          18
#define ROUND_TUNE              19
#define FINISH_HIM_TUNE         21
#define END_TUNE                22
#define JUKEBOX_BANK            5
#define TUNES                   3
#define LAUGH                   ((8 << 16) | 0xFF42)

#define EVENT_X                 0x3F2
#define KLASSIC_WAIT            30
#define SendButton              ((void (*)(int, int, int, int, int, int, int))0x002F0EB0)
#define StagePicked             ((void (*)(void))0x001898D0)
#define SetStage                ((void (*)(int stage))0x00165780)
#define StageSelectScreen       ((void *(*)(void))0x002F18F0)
#define PlaySoundNow            ((int (*)(int id))0x0012BF10)
#define SendToOpponent          ((int (*)(int kind, void *message))0x00341BE0)
#define PLAYING_ONLINE          (*(volatile unsigned char *)0x00660084 & 1)
#define STAGE_MESSAGE           0x00020003
#define WITH_KLASSIC_MUSIC      0x100

static const unsigned char klassic_stages[] = {
    2, 5, 7, 19, STAGE_LIVING_FOREST, STAGE_PORTAL, STAGE_DEAD_POOL, 0, 18, 17, 8, 1,
    STAGE_COURTYARD, STAGE_PIT, 3, 37, 9, 38, STAGE_SPIKE_ROOM
};

int Restored_KlassicFirst __attribute__((section(".data"))) = 0;
static int klassic_stage __attribute__((section(".data"))) = -1;
static int klassic_wanted;

static int KlassicNumber(int stage)
{
    int i;

    for (i = 0; i < (int)sizeof(klassic_stages); i++)
        if (klassic_stages[i] == stage)
            return i;
    return -1;
}

int Restored_KlassicSound(int id)
{
    const int *record = STAGE_RECORD;
    int tune;

    if (klassic_stage < 0 || klassic_stage != CURRENT_STAGE || (id >> 16) != JUKEBOX_BANK || !record)
        return -1;
    if (id == record[ROUND_ONE_TUNE] || id == record[ROUND_TUNE])
        tune = 0;
    else if (id == record[FINISH_HIM_TUNE])
        tune = 1;
    else if (id == record[END_TUNE])
        tune = 2;
    else
        return -1;
    return Restored_KlassicFirst + KlassicNumber(klassic_stage) * TUNES + tune;
}

void Restored_ForgetKlassic(void)
{
    klassic_stage = -1;
}

void *Restored_StageSelectOpens(void)
{
    klassic_stage = -1;
    return StageSelectScreen();
}

static int StageSelectIsOpen(void)
{
    const char *screen = StageSelectScreen();

    return screen && *(const int *)(screen + 0x68);
}

void Restored_StartInMenus(int port, int pressed, int owner, int bit, int event, int repeats, int fast)
{
    if (klassic_wanted > 0)
        klassic_wanted--;
    if ((pressed & (1 << bit)) && StageSelectIsOpen() && KlassicNumber(FORCED_STAGE) >= 0) {
        klassic_wanted = KLASSIC_WAIT;
        event = EVENT_X;
    }
    SendButton(port, pressed, owner, bit, event, repeats, fast);
}

void Restored_PickStage(void)
{
    int message[2];

    if (klassic_wanted > 0 && KlassicNumber(FORCED_STAGE) >= 0) {
        klassic_stage = FORCED_STAGE;
        PlaySoundNow(LAUGH);
        if (PLAYING_ONLINE) {
            message[0] = klassic_stage | WITH_KLASSIC_MUSIC;
            message[1] = 0;
            SendToOpponent(STAGE_MESSAGE, message);
        }
    }
    klassic_wanted = 0;
    StagePicked();
}

void Restored_StageMessage(int *message)
{
    int klassic = message[0] & WITH_KLASSIC_MUSIC;

    message[0] &= WITH_KLASSIC_MUSIC - 1;
    if (klassic) {
        klassic_stage = message[0];
        PlaySoundNow(LAUGH);
    } else if (!message[1]) {
        klassic_stage = -1;
    }
    SetStage(message[0]);
}
