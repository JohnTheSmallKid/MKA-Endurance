/*
 * Endurance round timer.
 *
 * In Endurance the timer counts UP from 0 instead of down. It keeps going
 * across every opponent in the run and the round can't end on time.
 *
 * From the Wii (mk7.dol):
 *   0x801943F0  timer setup at round start, 0 for the first opponent and
 *               left alone after that              -> Endurance_KeepTimer()
 *   0x80193968  every frame, count up and draw "%d" -> Endurance_TimerTick()
 *   0x80198F2C  winner check, no time over in mode 0x12
 */

#include "game.h"
#include "endurance.h"

#define FRAMES_PER_SECOND   60

static int InEndurance(void)
{
    return GetGameMode() == GAME_MODE_ENDURANCE;
}

/* Round winner without the time over rule, like the Wii does in Endurance.
 * The game already skips that rule when the timer is off so just flip it
 * off for the check. */
static int RoundWinnerWithoutTimeOver(void)
{
    int timer_off = ROUND_TIMER_OFF;
    int winner;

    ROUND_TIMER_OFF = 1;
    winner = Fight_DecideRoundWinner();
    ROUND_TIMER_OFF = timer_off;
    return winner;
}

static GameObject *drawn_label;     /* last label DrawTimer made */

static void DrawTimer(void)
{
    GameObject *old_label = StillValid(ROUND_TIMER_LABEL);
    GameObject *label;

    ROUND_TIMER_SHOWN = ROUND_TIMER;
    FormatText(TIMER_LABEL_TEXT, "%d", ROUND_TIMER);       /* not "%02d" */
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

/*
 * Holding the time during an opponent swap.
 *
 * The swap runs the game's own side reset and round setup, and those put
 * the timer (and its label) back to the round start value. That number sat
 * on screen while the next opponent dropped in, until FIGHT! put the real
 * time back. So for the whole swap the time is frozen at what it was, and
 * any label the game draws over it gets redrawn with the real time.
 */
#define HOLD_TIMER_PROCESS      0x7E04      /* game never uses this id */
#define HOLD_TIMER_PRIORITY     32

static volatile int hold_running, held_seconds, held_frames;

static void PutHeldTime(void)
{
    if (ROUND_TIMER != held_seconds) {
        ROUND_TIMER = held_seconds;
        ROUND_TIMER_FRAMES = held_frames;
    }
    if (GAME_FLAGS_4 & 0x04)
        return;                         /* HUD's hidden */
    if (ROUND_TIMER_SHOWN != held_seconds || StillValid(ROUND_TIMER_LABEL) != drawn_label)
        DrawTimer();
}

static void HoldTimerProcess(void)
{
    for (;;) {
        if (!InEndurance() || (GAME_FLAGS_1 & MATCH_OVER_FLAG))
            hold_running = 0;           /* run's over, leave the timer alone */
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

/* puts the held time back right now, for right after a game call that reset it */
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

/*
 * Replaces the game's timer tick (0x00168670) at all 3 call sites.
 * Outside Endurance it just calls the original.
 */
void Restored_PitKeepFightersIn(void);       /* pit.c */

int Endurance_TimerTick(void)
{
    Restored_PitKeepFightersIn();
    if (!InEndurance())
        return Fight_TimerTick();

    Endurance_ReadPlayerMoves();
    ROUND_WINNER = RoundWinnerWithoutTimeOver();
    if (ROUND_WINNER)
        return 0;

    /* Impossible's health drain/heal runs while fighting, round clock or not */
    if (!(GAME_FLAGS_0 & (STAGE_KILL_FLAG | 0x10 | 0x08)))
        Endurance_ImpossibleDrift();

    /* same checks the game uses for when the clock should run */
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

/*
 * Round start resets the timer, so in Endurance put back what it was
 * before (Wii 0x801943F0). Pass in the values from before round start.
 *
 * The Wii never sets "timer off" in Endurance no matter what the time
 * setting is, and it redraws the timer right away (0x8019454C ->
 * 0x80193968). Without the redraw the round start's own label (91, arcade
 * time + 1) sat there until FIGHT!.
 */
void Endurance_KeepTimer(int seconds, int frames, int timer_off)
{
    (void)timer_off;
    if (hold_running) {                 /* coming out of a swap */
        seconds = held_seconds;
        frames = held_frames;
        Endurance_ReleaseTimer();
    }
    if (endurance_run.current_opponent == 0 && Endurance_ImpossibleWins == 0) {
        ROUND_TIMER = 0;                /* new run, start at 0 */
        ROUND_TIMER_FRAMES = 0;
    } else {
        ROUND_TIMER = seconds;
        ROUND_TIMER_FRAMES = frames;
    }
    ROUND_TIMER_OFF = 0;                /* clock always runs */
    if (StillValid(ROUND_TIMER_LABEL) && !(GAME_FLAGS_4 & 0x04))
        DrawTimer();
    else
        ROUND_TIMER_SHOWN = -1;         /* gets drawn on the first tick */
}

/*
 * The timer HUD's "is the timer off?" check (0x001641C0, read at 0x00198358
 * to pick between the clock and the dragon logo, BAR_NOTIME). Round start
 * already set it from the time setting, but in Endurance the clock always
 * shows like on the Wii.
 */
int Endurance_IsTimerOff(void)
{
    if (InEndurance())
        return 0;
    return ROUND_TIMER_OFF;
}
