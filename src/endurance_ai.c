#include "game.h"
#include "endurance.h"
#include "cpu_brain.h"

#define AiJumpAction            ((void (*)(void))0x00258A50)
#define JUMP_DELAY_FRAMES       1
#define FREE_STATE              0

static const char *const GROUND_POUNDS[] = { "groundpound", "stomp", "quake", "tremor", "pound" };

static const char *last_animation;
static int jump_in;

static char Lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int Contains(const char *text, const char *word)
{
    int i, j;
    for (i = 0; text[i] && i < 20; i++) {
        for (j = 0; word[j] && Lower(text[i + j]) == word[j]; j++)
            ;
        if (!word[j])
            return 1;
    }
    return 0;
}

static int IsGroundPound(const char *animation)
{
    unsigned int k;
    if (!IsAnimation(animation))
        return 0;
    for (k = 0; k < sizeof GROUND_POUNDS / sizeof GROUND_POUNDS[0]; k++)
        if (Contains(animation + 4, GROUND_POUNDS[k]))
            return 1;
    return 0;
}

void Endurance_ReadPlayerMoves(Player *player, Player *cpu)
{
    const char *animation;

    if (!Endurance_ToughAi())
        return;
    if (!player || !cpu || !IsPointer(player->fighter) || !IsPointer(cpu->fighter) || !IsPointer(cpu->process))
        return;
    animation = FIGHTER_ANIMATION(player->fighter);
    if (animation != last_animation) {
        last_animation = animation;
        if (IsGroundPound(animation))
            jump_in = JUMP_DELAY_FRAMES;
    }
    if (jump_in > 0 && --jump_in == 0 && FIGHTER_STATE(cpu->fighter) == FREE_STATE) {
        SetProcessFunction(cpu->process, AiJumpAction);
        BRAIN_OF_SIDE(cpu->side)[BRAIN_ACTING] = 1;
    }
}

#define PickStringNormally      ((int (*)(int unused, int *category, int how))0x0025E6F0)
#define STRING_WORDS            16
#define END_OF_STRING           0xFFFFFFFFu
#define COMBO_LENGTH            3
#define COMBO_PERCENT           80
#define MAX_RECORDS             64

static int StringLength(const unsigned int *record)
{
    int n = 0;
    while (n < STRING_WORDS && record[n] != END_OF_STRING)
        n++;
    return n;
}

int Endurance_PickString(int unused, int *category, int how)
{
    int count, i, combos[MAX_RECORDS], found = 0;
    const unsigned int *records;

    if (!Endurance_ComboAi() || !IsPointer(category))
        return PickStringNormally(unused, category, how);
    count = category[0];
    records = (const unsigned int *)category[1];
    if (count > 0 && IsPointer(records) && (Endurance_ImpossibleArcade() || Random(100) < COMBO_PERCENT)) {
        for (i = 0; i < count && found < MAX_RECORDS; i++)
            if (StringLength(records + STRING_WORDS * i) >= COMBO_LENGTH)
                combos[found++] = i;
        if (found)
            return combos[Random(found)];
    }
    return PickStringNormally(unused, category, how);
}

#define PickPlanNormally        ((int (*)(volatile int *brain))0x0025BF60)
#define LONGEST_HOLD_FRAMES     600
#define IDLE_FRAMES             40
#define IMPOSSIBLE_IDLE_FRAMES  4
#define BRAIN_RANK              7
#define BRAIN_CAUGHT            85
#define PLAN_WAIT               0
#define PLAN_ATTACK             1
#define PLAN_KEEP_AWAY          2
#define STILL_DISTANCE          0.01f

typedef struct Watch {
    int idle_since;
    Vector3 last;
} Watch;

static Watch watches[2];

static Player *PlayerOfBrain(volatile int *brain)
{
    int side = (brain == BRAIN_OF_SIDE(1)) ? 1 : 0;
    return PLAYER_1->side == side ? PLAYER_1 : PLAYER_2;
}

static float Distance2(const Vector3 *a, const Vector3 *b)
{
    float x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    return x * x + y * y + z * z;
}

#define ReadFight               ((void (*)(void))0x00254EB0)

void Endurance_ReadFight(void)
{
    volatile int *brain;
    int side;

    ReadFight();
    if (!Endurance_ImpossibleArcade())
        return;
    for (side = 0; side < 2; side++) {
        brain = BRAIN_OF_SIDE(side);
        brain[BRAIN_RANK] = 4;
        if (brain[BRAIN_CAUGHT] < 4)
            brain[BRAIN_CAUGHT] = 4;
    }
}

int Endurance_PickPlan(volatile int *brain)
{
    int now = AI_FRAME_COUNTER;
    Player *cpu = PlayerOfBrain(brain);
    Watch *watch = &watches[brain == BRAIN_OF_SIDE(1)];
    Vector3 *position;
    int impossible = Endurance_ImpossibleArcade();
    int plan;

    if (brain[BRAIN_PLAN_UNTIL] - now > LONGEST_HOLD_FRAMES)
        brain[BRAIN_PLAN_UNTIL] = now;

    if (!IsPointer(cpu->fighter) || !IsPointer(cpu->body))
        return PickPlanNormally(brain);
    position = BODY_POSITION(cpu->body);
    if (FIGHTER_STATE(cpu->fighter) != FREE_STATE ||
        Distance2(position, &watch->last) > STILL_DISTANCE * STILL_DISTANCE ||
        now < watch->idle_since) {
        watch->idle_since = now;
    } else if (now - watch->idle_since >= (impossible ? IMPOSSIBLE_IDLE_FRAMES : IDLE_FRAMES)) {
        brain[BRAIN_PLAN_UNTIL] = now;
        watch->idle_since = now;
    }
    watch->last = *position;
    plan = PickPlanNormally(brain);
    if (impossible && (plan == PLAN_WAIT || plan == PLAN_KEEP_AWAY))
        plan = PLAN_ATTACK;
    if (impossible && Endurance_Punish)
        plan = PLAN_ATTACK;
    Endurance_Punish = 0;
    return plan;
}
