#include "game.h"
#include "endurance.h"

static int RoundWinnerWithoutTimeOver(void)
{
    int timer_off = ROUND_TIMER_OFF;
    int winner;

    ROUND_TIMER_OFF = 1;
    winner = Fight_DecideRoundWinner();
    ROUND_TIMER_OFF = timer_off;
    return winner;
}

static GameObject *drawn_label;

static void DrawTimer(void)
{
    GameObject *old_label = StillValid(ROUND_TIMER_LABEL);
    GameObject *label;

    ROUND_TIMER_SHOWN = ROUND_TIMER;
    FormatText(TIMER_LABEL_TEXT, "%d", ROUND_TIMER);
    if (old_label)
        DestroyObject(old_label);
    label = CreateTextCentred(TIMER_LABEL_ID, TIMER_LABEL_FONT, TIMER_LABEL_TEXT,
                              SCREEN_WIDTH / 2, TIMER_LABEL_Y, TIMER_LABEL_LAYER);
    drawn_label = label;
    if (label) {
        ROUND_TIMER_LABEL->object = label;
        ROUND_TIMER_LABEL->id = label->id;
    }
}

#define HOLD_TIMER_PROCESS      0x7E04
#define HOLD_TIMER_PRIORITY     32

static volatile int hold_running, held_seconds, held_frames;

static void PutHeldTime(void)
{
    if (ROUND_TIMER != held_seconds) {
        ROUND_TIMER = held_seconds;
        ROUND_TIMER_FRAMES = held_frames;
    }
    if (GAME_FLAGS_4 & 0x04)
        return;
    if (ROUND_TIMER_SHOWN != held_seconds || StillValid(ROUND_TIMER_LABEL) != drawn_label)
        DrawTimer();
}

static void HoldTimerProcess(void)
{
    for (;;) {
        if (!InEndurance() || (GAME_FLAGS_1 & MATCH_OVER_FLAG))
            hold_running = 0;
        if (hold_running)
            PutHeldTime();
        WaitFrames(1.0f);
    }
}

void Endurance_HoldTimer(void)
{
    held_seconds = ROUND_TIMER;
    held_frames = ROUND_TIMER_FRAMES;
    hold_running = 1;
    if (!FindProcess(HOLD_TIMER_PROCESS))
        CreateProcess(HOLD_TIMER_PROCESS, HOLD_TIMER_PRIORITY, HoldTimerProcess, 0, 0);
}

void Endurance_RestoreHeldTimer(void)
{
    if (hold_running)
        PutHeldTime();
}

void Endurance_ReleaseTimer(void)
{
    if (!hold_running)
        return;
    hold_running = 0;
    KillProcesses(HOLD_TIMER_PROCESS);
}

void Restored_PitKeepFightersIn(void);
void Restored_Faces(void);
void AirTest_Tick(void);
void InputOnline_Tick(void);

int Endurance_TimerTick(void)
{
    Restored_PitKeepFightersIn();
    Restored_Faces();
#ifdef AIR_TEST
    AirTest_Tick();
#endif
#ifdef INPUT_ONLINE
    InputOnline_Tick();
#endif
    if (!InEndurance()) {
        if (Endurance_ImpossibleArcade() && !(GAME_FLAGS_0 & (STAGE_KILL_FLAG | 0x10 | 0x08)))
            Endurance_ImpossibleArcadeFight();
        return Fight_TimerTick();
    }

    Endurance_ReadPlayerMoves(endurance_run.player, endurance_run.cpu);
    ROUND_WINNER = RoundWinnerWithoutTimeOver();
    if (ROUND_WINNER)
        return 0;

    if (!(GAME_FLAGS_0 & (STAGE_KILL_FLAG | 0x10 | 0x08)))
        Endurance_ImpossibleDrift();

    if (ROUND_TIMER_OFF || (GAME_FLAGS_0 & (STAGE_KILL_FLAG | 0x10 | 0x08)))
        return 1;

    if (++ROUND_TIMER_FRAMES > FRAMES_PER_SECOND) {
        ROUND_TIMER_FRAMES = 0;
        ROUND_TIMER++;
    }

    if (ROUND_TIMER_SHOWN != ROUND_TIMER && !(GAME_FLAGS_4 & 0x04))
        DrawTimer();
    return 1;
}

void Endurance_KeepTimer(int seconds, int frames, int timer_off)
{
    (void)timer_off;
    if (hold_running) {
        seconds = held_seconds;
        frames = held_frames;
        Endurance_ReleaseTimer();
    }
    if (endurance_run.current_opponent == 0 && Endurance_ImpossibleWins == 0) {
        ROUND_TIMER = 0;
        ROUND_TIMER_FRAMES = 0;
    } else {
        ROUND_TIMER = seconds;
        ROUND_TIMER_FRAMES = frames;
    }
    ROUND_TIMER_OFF = 0;
    if (StillValid(ROUND_TIMER_LABEL) && !(GAME_FLAGS_4 & 0x04))
        DrawTimer();
    else
        ROUND_TIMER_SHOWN = -1;
}

int Endurance_IsTimerOff(void)
{
    if (InEndurance())
        return 0;
    return ROUND_TIMER_OFF;
}
