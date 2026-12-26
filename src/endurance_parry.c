#include "game.h"
#include "endurance.h"
#include "cpu_brain.h"

#define ParryMove               ((void (*)(void))0x001FE960)
#define StopBlocking            ((void (*)(void))0x001F1040)
#define BreakNormally           ((int (*)(void))0x00255EB0)
#define HitBackNormally         ((int (*)(volatile int *brain))0x0025F270)

#define BREAKERS                0x37C
#define ATTACKS_DONE            0x3AC
#define REACTION_FLAGS(r)       (*(const int *)(0x005A72C0 + 24 * (r) + 20))
#define REACTIONS               420
#define CAN_BE_PARRIED          0x2000

#define STATE_ATTACK_BIT        0x1000
#define STATE_HIT_BITS          0x600
#define STATE_PARRY             0x203
#define STATE_PARRY_MISSED      0x204
#define STATE_BLOCK             0xA00
#define STATE_BLOCK_LAST        0xA03
#define STATE_BLOCKED_HIT       0xF00

#define PARRY_RANGE             6.0f
#define PARRY_FIRST_SEEN        40
#define PARRY_PER_TIME_SEEN     20
#define PARRY_MOST              95
#define PARRY_LEAD_FRAMES       8
#define PARRY_GUESS_FRAMES      2
#define STRING_ENDS_FRAMES      20
#define HIT_BACK_PERCENT        100
#define BREAKERS_LEFT           3

#define REMEMBERED              96

typedef struct Attack {
    unsigned short string;
    unsigned char seen;
    unsigned char hits_at;
    unsigned char no_parry;
} Attack;

static Attack attacks[REMEMBERED];
static int oldest;
static Attack *attack;
static const char *animation;
static unsigned int string;
static int attacks_done, attack_frames, idle_frames, parry_in, planned, parried, combo_hits, landed;
int Endurance_Punish;

static unsigned int AddAnimation(unsigned int hash, const char *name)
{
    int i;
    for (i = 4; i < 28 && name[i] > ' '; i++)
        hash = hash * 33 + (unsigned char)name[i];
    return (hash ^ (hash >> 16)) & 0xFFFF;
}

static Attack *Remember(unsigned int key)
{
    Attack *a;
    int i;
    for (i = 0; i < REMEMBERED; i++)
        if (attacks[i].seen && attacks[i].string == key)
            return &attacks[i];
    a = &attacks[oldest];
    oldest = (oldest + 1) % REMEMBERED;
    a->string = key;
    a->seen = a->hits_at = a->no_parry = 0;
    return a;
}

static int ParryChance(const Attack *a)
{
    int chance = PARRY_FIRST_SEEN + PARRY_PER_TIME_SEEN * (a->seen - 1);
    if (a->no_parry)
        return 0;
    return chance > PARRY_MOST ? PARRY_MOST : chance;
}

static int Blocking(int state)
{
    return state >= STATE_BLOCK && state <= STATE_BLOCK_LAST;
}

static void ParryProcess(void)
{
    if (Blocking(FIGHTER_STATE(SELF_FIGHTER))) {
        FIGHTER_PREVIOUS_STATE(SELF_FIGHTER) = FIGHTER_STATE(SELF_FIGHTER);
        FIGHTER_STATE(SELF_FIGHTER) = 0;
        StopBlocking();
    }
    ContinueAs(ParryMove);
}

void Endurance_WatchPlayer(Player *player, Player *cpu)
{
    volatile int *brain = BRAIN_OF_SIDE(cpu->side);
    const char *now;
    int state, started;

    if (!IsPointer(player->fighter) || !IsPointer(cpu->fighter) || !IsPointer(cpu->process))
        return;
    WORD(cpu->fighter, BREAKERS) = BREAKERS_LEFT;

    if (!(FIGHTER_STATE(player->fighter) & STATE_ATTACK_BIT)) {
        if (animation && !landed && BRAIN_DISTANCE(brain) < PARRY_RANGE) {
            Endurance_Punish = 1;
            brain[BRAIN_PLAN_UNTIL] = AI_FRAME_COUNTER;
        }
        planned = parry_in = 0;
        animation = 0;
        if (++idle_frames > STRING_ENDS_FRAMES)
            string = 0;
        return;
    }
    idle_frames = 0;
    now = FIGHTER_ANIMATION(player->fighter);
    if (!IsAnimation(now))
        return;

    state = FIGHTER_STATE(cpu->fighter);
    started = now != animation || WORD(player->fighter, ATTACKS_DONE) != attacks_done;
    animation = now;
    attacks_done = WORD(player->fighter, ATTACKS_DONE);
    if (started) {
        string = AddAnimation(string, now);
        attack = Remember(string);
        if (attack->seen < 255)
            attack->seen++;
        attack_frames = landed = 0;
        planned = Random(100) < ParryChance(attack);
        parry_in = attack->hits_at > PARRY_LEAD_FRAMES ? attack->hits_at - PARRY_LEAD_FRAMES
                                                       : attack->hits_at ? 1 : PARRY_GUESS_FRAMES;
    } else {
        attack_frames++;
        if (state == STATE_BLOCKED_HIT && attack && !attack->hits_at && attack_frames < 250)
            attack->hits_at = attack_frames + 1;
    }

    if (planned && parry_in > 0 && --parry_in == 0) {
        if ((state == 0 || Blocking(state)) && BRAIN_DISTANCE(brain) < PARRY_RANGE) {
            SetProcessFunction(cpu->process, ParryProcess);
            brain[BRAIN_ACTING] = 1;
        } else {
            planned = 0;
        }
    }
}

int Endurance_HitLands(char *victim, int reaction)
{
    int state = FIGHTER_STATE(victim);

    if (!Endurance_ImpossibleArcade() || !WORD(victim, 0x40C))
        return state;
    parried = 0;
    landed = 1;
    combo_hits = (state & STATE_HIT_BITS) && state < STATE_BLOCK && state != STATE_PARRY &&
                 state != STATE_PARRY_MISSED ? combo_hits + 1 : 1;
    if (attack && !attack->hits_at && attack_frames < 250)
        attack->hits_at = attack_frames + 1;
    if (reaction < 0 || reaction >= REACTIONS || !(REACTION_FLAGS(reaction) & CAN_BE_PARRIED)) {
        if (planned && attack && (state == STATE_PARRY || state == STATE_PARRY_MISSED))
            attack->no_parry = 1;
        return state;
    }
    if (state == STATE_PARRY_MISSED && planned)
        state = STATE_PARRY;
    if (state == STATE_PARRY) {
        parried = 1;
        BRAIN_OF_SIDE(PLAYER_1->fighter == (Fighter *)victim ? PLAYER_1->side : PLAYER_2->side)
            [BRAIN_PLAN_UNTIL] = AI_FRAME_COUNTER;
    }
    return state;
}

int Endurance_BreakCombo(void)
{
    int chance;

    if (!Endurance_ImpossibleArcade())
        return BreakNormally();
    if (parried)
        return 0;
    chance = combo_hits <= 1 ? 15 : combo_hits == 2 ? 70 : 100;
    if (attack)
        chance += 10 * (attack->seen - 1);
    return Random(100) < chance;
}

int Endurance_HitBack(volatile int *brain)
{
    return Endurance_ImpossibleArcade() ? HIT_BACK_PERCENT : HitBackNormally(brain);
}
