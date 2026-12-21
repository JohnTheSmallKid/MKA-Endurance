/*
 * Endurance only. Makes the CPU jump ground pounds and fight with its combos.
 *
 * The game's AI decides how to answer an attack from the attacker's state
 * (0x0025BC00) and it only ever blocks, ducks, sidesteps or hits back. It
 * never jumps. So it would block Goro's Tremor Pound and get knocked down
 * every single time. It does jump Dairou's tombstone but that's because it's
 * a projectile and the AI checks for those on its own.
 * A ground pound is just state 0x1200 like every other attack, so the only
 * way to tell it apart is the animation. Fighter +0xB50 points at the .mka
 * that's playing and the name comes right after its "MKA\x0b" tag.
 *
 * So when the player starts a ground pound, stomp or quake animation the CPU
 * gets the AI's own jump on the next frame. Same thing the AI does when it
 * picks a jump itself (0x002551D0 case 3): its process gets switched to
 * 0x00258A50 (jump then back to stance) and the brain's "acting" word
 * (+0x70) gets set.
 *
 * Runs every frame from Endurance_TimerTick, which only runs in Endurance.
 * Only on max and Impossible, the lower difficulties let you stomp them.
 */

#include "game.h"
#include "endurance.h"

#define FIGHTER_ANIMATION(f)    (*(const char *volatile *)((char *)(f) + 0xB50))
#define FIGHTER_STATE_WORD(f)   (*(volatile int *)((char *)(f) + 0x388))
#define XferProcess             ((void (*)(GameObject *process, void (*function)(void)))0x0012ECF0)   /* ermaccer's xfer_proc */
#define AiJumpAction            ((void (*)(void))0x00258A50)
#define BRAIN_OF_SIDE(side)     ((volatile int *)((side) ? 0x006B32D0 : 0x006B3430))
#define BRAIN_ACTING            28          /* word index, every AI action sets it */
#define JUMP_DELAY_FRAMES       1           /* right away or the AI starts blocking it */
#define FREE_STATE              0

static const char *const GROUND_POUNDS[] = { "groundpound", "stomp", "quake", "tremor", "pound" };

static const char *last_animation;
static int jump_in;

static int Valid(const void *p)
{
    unsigned int a = (unsigned int)p;
    return a >= 0x00100000 && a < 0x02000000;
}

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
    if (!Valid(animation) || animation[0] != 'M' || animation[1] != 'K' || animation[2] != 'A')
        return 0;
    for (k = 0; k < sizeof GROUND_POUNDS / sizeof GROUND_POUNDS[0]; k++)
        if (Contains(animation + 4, GROUND_POUNDS[k]))
            return 1;
    return 0;
}

void Endurance_ReadPlayerMoves(void)
{
    Player *player = endurance_run.player;
    Player *cpu = endurance_run.cpu;
    const char *animation;

    if (!Endurance_ToughAi())
        return;
    if (!player || !cpu || !Valid(player->fighter) || !Valid(cpu->fighter) || !Valid(cpu->process))
        return;
    animation = FIGHTER_ANIMATION(player->fighter);
    if (animation != last_animation) {
        last_animation = animation;
        if (IsGroundPound(animation))
            jump_in = JUMP_DELAY_FRAMES;
    }
    if (jump_in > 0 && --jump_in == 0 && FIGHTER_STATE_WORD(cpu->fighter) == FREE_STATE) {
        XferProcess(cpu->process, AiJumpAction);
        BRAIN_OF_SIDE(cpu->side)[BRAIN_ACTING] = 1;
    }
}

/*
 * Combos.
 *
 * The AI attacks with "strings" from each style's AI lists. A record is up
 * to 16 moves and -1 ends it, and they're grouped by situation. 0x0025E1B0
 * asks 0x0025E6F0 for a record from a group and plays it.
 * The lists have the single hits first and the combos after, and the game's
 * pick only leans to the end at high skill, so the CPU mostly just throws
 * one hit at a time. In Endurance it picks a string of 3+ moves most of
 * the time instead.
 */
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

    if (!Endurance_ComboAi() || !Valid(category))
        return PickStringNormally(unused, category, how);
    count = category[0];
    records = (const unsigned int *)category[1];
    if (count > 0 && Valid(records) && Random(100) < COMBO_PERCENT) {
        for (i = 0; i < count && found < MAX_RECORDS; i++)
            if (StringLength(records + STRING_WORDS * i) >= COMBO_LENGTH)
                combos[found++] = i;
        if (found)
            return combos[Random(found)];
    }
    return PickStringNormally(unused, category, how);
}

/*
 * The CPU standing still for a few seconds, Arcade and Endurance both.
 *
 * The AI works off a plan (0x0025BF60 picks one of the nine in 0x005AD250)
 * and keeps it until the frame counter reaches the brain's +0x24. A plan
 * runs 2 to 6 seconds, and some of them are just waiting around. Plus the
 * frame counter gets reset to 0 (0x003C0988) without the brains hearing
 * about it, so a plan can end up held way longer than it was ever meant to.
 *
 * So right before the game picks (its only call, 0x0024B11C):
 *   a hold more than 10 seconds out gets cut down to now
 *   if the CPU's been in plain stance, not moving, for 40 frames, it picks
 *     a new plan right now instead of waiting the old one out
 * Novice too. It still barely attacks there, it just doesn't stand there
 * like a statue.
 */
#define PickPlanNormally        ((int (*)(volatile int *brain))0x0025BF60)
#define AI_FRAME_COUNTER        (*(volatile int *)0x0064DEB0)   /* $gp - 0x6240, the one the AI goes by */
#define BRAIN_PLAN_UNTIL        9           /* word index, +0x24 */
#define LONGEST_HOLD_FRAMES     600
#define IDLE_FRAMES             40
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

int Endurance_PickPlan(volatile int *brain)
{
    int now = AI_FRAME_COUNTER;
    Player *cpu = PlayerOfBrain(brain);
    Watch *watch = &watches[brain == BRAIN_OF_SIDE(1)];
    Vector3 *position;

    if (brain[BRAIN_PLAN_UNTIL] - now > LONGEST_HOLD_FRAMES)
        brain[BRAIN_PLAN_UNTIL] = now;

    if (!Valid(cpu->fighter) || !Valid(cpu->body))
        return PickPlanNormally(brain);
    position = BODY_POSITION(cpu->body);
    if (FIGHTER_STATE(cpu->fighter) != FREE_STATE ||
        Distance2(position, &watch->last) > STILL_DISTANCE * STILL_DISTANCE ||
        now < watch->idle_since) {
        watch->idle_since = now;                /* doing something, or the counter got reset */
    } else if (now - watch->idle_since >= IDLE_FRAMES) {
        brain[BRAIN_PLAN_UNTIL] = now;          /* standing there: pick again now */
        watch->idle_since = now;
    }
    watch->last = *position;
    return PickPlanNormally(brain);
}
