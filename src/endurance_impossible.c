/*
 * IMPOSSIBLE, a secret difficulty past MAX.
 *
 * To turn it on hold L1+R1 while moving the CPU difficulty onto MAX in
 * Options (the option setter 0x00294D50 is hooked at its only call). If it's
 * already on MAX hold L1+R1 and press right. That doesn't set anything, it
 * only reads the value, so the getter (0x00294E90) checks for it too. Move
 * it off MAX and it's off again. While it's on the Kombat menu says IMPOSSIBLE
 * ENDURANCE and IMPOSSIBLE ARCADE. That's done by answering the menu text
 * lookup (0x002F6520) for those two keys.
 *
 * Impossible Endurance:
 *   every opponent takes 3 rounds, then they blow up and the run keeps going
 *   both of you start every round on full health, then the CPU slowly heals
 *     and you slowly drain
 *   a Kreate-A-Fighter only gets bosses and super bosses
 *   the CPU is at its strongest
 * Impossible Arcade gets the same strongest AI and combos.
 */

#include "game.h"
#include "endurance.h"

#define DIFFICULTY_OPTION       0x332C      /* 13100, the CPU difficulty */
#define HARD_DIFFICULTY         3
#define MAX_DIFFICULTY          4
/* the game's own (0x00294D50 / 0x00294E90), through ladder.c for its two rows */
void Ladder_SetOption(int option, int value);
int Ladder_GetOption(int option);
#define SetOptionNormally       Ladder_SetOption
#define GetOptionNormally       Ladder_GetOption
#define FindStringNormally      ((const char *(*)(void *strings, const char *key))0x00240370)

/* buttons being held, one word per pad (same thing 0x001636F0 reads,
 * ermaccer's check_switch in MKAHook) */
#define PAD_HELD(pad)           (*(volatile unsigned int *)(0x0066025C + 0x20 * (pad)))
#define PAD_L1                  0x04
#define PAD_R1                  0x08

#define IMPOSSIBLE_ROUNDS       3
/* percent of a full bar per second */
#define CPU_HEAL_PER_SECOND     1.5f
#define PLAYER_DRAIN_PER_SECOND 1.5f        /* goes all the way down, hit empty and you lose */
#define FRAMES_PER_SECOND       60.0f

int Endurance_Impossible;
int Endurance_ImpossibleWins;           /* rounds you've won against this opponent */

static const char IMPOSSIBLE_ENDURANCE_LABEL[] = "IMPOSSIBLE ENDURANCE";
static const char IMPOSSIBLE_ARCADE_LABEL[] = "IMPOSSIBLE ARCADE";

static int SameText(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int ComboHeld(void)
{
    unsigned int held = PAD_HELD(0) | PAD_HELD(1);
    return (held & (PAD_L1 | PAD_R1)) == (PAD_L1 | PAD_R1);
}

void Endurance_SetOption(int option, int value)
{
    if (option == DIFFICULTY_OPTION) {
        if (value != MAX_DIFFICULTY)
            Endurance_Impossible = 0;
        else if (ComboHeld())
            Endurance_Impossible = 1;
    }
    SetOptionNormally(option, value);
}

int Endurance_GetOption(int option)
{
    int value = GetOptionNormally(option);
    if (option == DIFFICULTY_OPTION && value == MAX_DIFFICULTY && ComboHeld())
        Endurance_Impossible = 1;
    return value;
}

/* the menu scripts looking up the text for a key (0x002F6520) */
const char *Endurance_FindString(void *strings, const char *key)
{
    if (Endurance_Impossible && key) {
        if (SameText(key, "endurance"))
            return IMPOSSIBLE_ENDURANCE_LABEL;
        if (SameText(key, "arcade_submenu_KOMBAT"))     /* Kombat menu's ARCADE */
            return IMPOSSIBLE_ARCADE_LABEL;
    }
    return FindStringNormally(strings, key);
}

/* the CPU difficulty from Options, 0 novice to 4 max */
int Endurance_Difficulty(void)
{
    return GetOptionNormally(DIFFICULTY_OPTION);
}

/* strongest AI: Endurance on max, and Impossible (Endurance or Arcade) */
int Endurance_ToughAi(void)
{
    int mode = GetGameMode();
    if (mode == GAME_MODE_ENDURANCE)
        return Endurance_Impossible || Endurance_Difficulty() >= MAX_DIFFICULTY;
    return Endurance_Impossible && mode == GAME_MODE_ARCADE;
}

/* the CPU fights with its combo strings: Endurance from hard up, and the strongest AI */
int Endurance_ComboAi(void)
{
    if (GetGameMode() == GAME_MODE_ENDURANCE && Endurance_Difficulty() >= HARD_DIFFICULTY)
        return 1;
    return Endurance_ToughAi();
}

int Endurance_ImpossibleRun(void)
{
    return Endurance_Impossible && GetGameMode() == GAME_MODE_ENDURANCE;
}

/* every frame of an Endurance round while you're fighting */
void Endurance_ImpossibleDrift(void)
{
    Player *player = endurance_run.player;
    Player *cpu = endurance_run.cpu;

    if (!Endurance_ImpossibleRun() || !player || !cpu)
        return;
    if (cpu->health > 0.0f && cpu->health < cpu->max_health) {
        cpu->health += cpu->max_health * (CPU_HEAL_PER_SECOND / 100.0f / FRAMES_PER_SECOND);
        if (cpu->health > cpu->max_health)
            cpu->health = cpu->max_health;
    }
    if (player->health > 0.0f) {
        player->health -= player->max_health * (PLAYER_DRAIN_PER_SECOND / 100.0f / FRAMES_PER_SECOND);
        if (player->health < 0.0f)
            player->health = 0.0f;
    }
}

/* after you win a round, 1 if this opponent still has rounds left */
int Endurance_ImpossibleRoundsLeft(void)
{
    if (!Endurance_ImpossibleRun())
        return 0;
    return Endurance_ImpossibleWins + 1 < IMPOSSIBLE_ROUNDS;
}
