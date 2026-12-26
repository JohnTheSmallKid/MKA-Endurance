#include "game.h"
#include "endurance.h"
#include "cpu_brain.h"

#define FinishDecisionNormally  ((int (*)(void))0x00256A70)
#define PickFatalityNormally    ((int (*)(void))0x00525180)
#define FindScriptData          ((int *(*)(const char *name, int unused, void *script))0x00215DF0)
#define NextFatalityMoveNormally ((int (*)(void))0x005252A0)
#define FighterHasMove          ((int (*)(Fighter *fighter, int move))0x00529DB0)
#define MoveFits                ((int (*)(Fighter *fighter, int needs, int side))0x0052A2E0)
#define FighterSide             ((int (*)(int body))0x001E5650)
#define TickFatalityClock       ((void (*)(float *time))0x00529490)
#define IsBoss                  ((int (*)(Fighter *fighter))0x00186680)
void Game_PlayFighterAnimation(int animation, int flags, float blend);
#define BLEND                   0.25f
#define AnimationProcess        ((void (*)(void))0x00159840)

#define OTHER_FIGHTER           (*(Fighter **)0x0064DFB4)
#define THIS_ANIMATION_PROCESS  (*(GameObject **)0x0064DFB0)
#define FATALITY_ALLOWED        (*(volatile int *)0x0064E11C)
#define FATALITY_STARTED        (*(volatile int *)0x0064E118)
#define FATALITY_SCRIPT         (*(void **)0x0064F3E8)
#define FATALITY_MOVES          (*(volatile int *)0x0064F3FC)
#define FATALITY_ATTACKER       (*(Fighter **)0x0064F3F0)
#define FATALITY_TIME           (*(volatile float *)0x0064F3DC)
#define FATALITY_FLAGS          (*(volatile unsigned char *)0x0064F3D8)
#define FATALITY_OVER           (*(volatile int *)0x0064E120)

#define FIGHTER_STYLE           0x44C
#define STYLE_STAND             108
#define STYLE_DUCK              188
#define HOLD_LAST_FRAME         0x40

#define STATE_FREE              0
#define STATE_GOING_DOWN        0x100
#define STATE_DUCKING           0x101
#define STATE_DIZZY             0x4203

#define BRAIN_FINISH            46
#define FINISH_UNDECIDED        0
#define FINISH_HIT              1
#define FINISH_FATALITY         2

#define TOO_CLOSE               2.0f
#define TOO_FAR                 6.0f

#define WAIT_FOR_FINISH_HIM     300
#define DUCKS                   4
#define DOWN_FRAMES             10.0f
#define UP_FRAMES               9.0f
#define FATALITY_PERCENT        80
#define ULTIMATE_PERCENT        70
#define ULTIMATE_MOVES          11
#define TRANSITION_PERCENT      30
#define LONGEST_HOLD            420

#define MOVES                   128
#define MOVE_WORDS              10
#define MOVE_KIND               0
#define MOVE_NEEDS              1
#define MOVE_FLAGS              3
#define MOVE_ID                 4
#define FINISHER                3
#define TRANSITION              1

enum { TAUNT_WALK, TAUNT_DUCK, TAUNT_DONE };
static int taunt, ultimate, waited, finishing, held_frames;
static unsigned char used[MOVES];

static Player *ThisPlayer(void)
{
    return PLAYER_1->fighter == SELF_FIGHTER ? PLAYER_1 : PLAYER_2;
}

static Player *OtherPlayer(void)
{
    return PLAYER_1->fighter == SELF_FIGHTER ? PLAYER_2 : PLAYER_1;
}

static void TauntProcess(void)
{
    int i, style;

    StopMoving();
    SetProcessFunction(THIS_ANIMATION_PROCESS, AnimationProcess);
    for (i = 0; i < DUCKS && FIGHTER_STATE(OTHER_FIGHTER) == STATE_DIZZY; i++) {
        style = WORD(SELF_FIGHTER, FIGHTER_STYLE);
        SetFighterState(STATE_GOING_DOWN);
        ANIMATOR_FLAGS(SELF_ANIMATOR) |= HOLD_LAST_FRAME;
        Game_PlayFighterAnimation(WORD(style, STYLE_DUCK), 0, BLEND);
        SetFighterState(STATE_DUCKING);
        WaitFrames(DOWN_FRAMES);
        Game_PlayFighterAnimation(WORD(style, STYLE_STAND), 0x20, BLEND);
        WaitFrames(UP_FRAMES);
        SetFighterState(STATE_FREE);
    }
    BRAIN_OF_SIDE(ThisPlayer()->side)[BRAIN_FINISH] = Random(100) < FATALITY_PERCENT ? FINISH_FATALITY : FINISH_HIT;
    taunt = TAUNT_DONE;
    ContinueAs(FIGHTER_BACK_TO_FIGHTING);
}

int Endurance_FinishDecision(void)
{
    volatile int *brain;
    Player *cpu;
    float distance;

    if (!Endurance_ImpossibleArcade() || FATALITY_STARTED || IsBoss(SELF_FIGHTER) ||
        FIGHTER_STATE(OTHER_FIGHTER) != STATE_DIZZY)
        return FinishDecisionNormally();

    if (!FATALITY_ALLOWED) {
        if (OtherPlayer()->health > 0.0f || waited >= WAIT_FOR_FINISH_HIM)
            return FinishDecisionNormally();
        waited++;
        return 1;
    }
    waited = 0;

    cpu = ThisPlayer();
    brain = BRAIN_OF_SIDE(cpu->side);
    if (brain[BRAIN_FINISH] == FINISH_UNDECIDED) {
        brain[BRAIN_FINISH] = FINISH_FATALITY;
        taunt = TAUNT_WALK;
        return 1;
    }
    if (taunt == TAUNT_DUCK) {
        if (brain[BRAIN_ACTING])
            return 1;
        taunt = TAUNT_DONE;
    }
    distance = BRAIN_DISTANCE(brain);
    if (taunt == TAUNT_WALK && distance > TOO_CLOSE && distance < TOO_FAR) {
        taunt = TAUNT_DUCK;
        SetProcessFunction(cpu->process, TauntProcess);
        brain[BRAIN_ACTING] = 1;
        return 1;
    }
    return FinishDecisionNormally();
}

int Endurance_PickFatality(void)
{
    int i;
    finishing = held_frames = 0;
    for (i = 0; i < MOVES; i++)
        used[i] = 0;
    ultimate = Endurance_ImpossibleArcade() && Random(100) < ULTIMATE_PERCENT;
    return PickFatalityNormally();
}

static int PickMove(const int *table, int finisher, int transition, int repeats)
{
    int i, found = 0, picked = -1, side = FighterSide(WORD(SELF_FIGHTER, 0x18));

    for (i = 0; i < MOVES; i++) {
        const int *move = table + MOVE_WORDS * i;
        if (!move[MOVE_ID] || (used[i] && !repeats))
            continue;
        if ((move[MOVE_KIND] == FINISHER) != finisher || (move[MOVE_FLAGS] & TRANSITION) != transition)
            continue;
        if (!FighterHasMove(SELF_FIGHTER, move[MOVE_ID]) || !MoveFits(SELF_FIGHTER, move[MOVE_NEEDS], side))
            continue;
        if (Random(++found) == 0)
            picked = i;
    }
    if (picked < 0)
        return 0;
    used[picked] = 1;
    finishing = finisher;
    return table[MOVE_WORDS * picked + MOVE_ID];
}

int Endurance_NextFatalityMove(void)
{
    const int *table;
    int move = 0;

    held_frames = 0;
    if (!Endurance_ImpossibleArcade() || !ultimate) {
        move = NextFatalityMoveNormally();
        if (!move)
            finishing = 1;
        return move;
    }
    if (finishing || (FATALITY_FLAGS & 2) || FATALITY_TIME <= 0.0f || FATALITY_OVER)
        return 0;
    table = FindScriptData("caf_switch_table", 0, FATALITY_SCRIPT);
    if (!table)
        return NextFatalityMoveNormally();
    if (FATALITY_MOVES < ULTIMATE_MOVES - 1) {
        if (FATALITY_MOVES > 1 && Random(100) < TRANSITION_PERCENT)
            move = PickMove(table, 0, TRANSITION, 0);
        if (!move)
            move = PickMove(table, 0, 0, 0);
        if (!move)
            move = PickMove(table, 0, TRANSITION, 0);
        if (!move)
            move = PickMove(table, 0, 0, 1);
    }
    return move ? move : PickMove(table, 1, 0, 1);
}

void Endurance_FatalityClock(float *time)
{
    if (Endurance_ImpossibleArcade() && FATALITY_STARTED && FATALITY_ATTACKER &&
        WORD(FATALITY_ATTACKER, 0x40C) && !finishing && held_frames++ < LONGEST_HOLD &&
        FATALITY_TIME > 0.0f && FATALITY_TIME < 1.0f)
        FATALITY_TIME = 1.0f;
    TickFatalityClock(time);
}
