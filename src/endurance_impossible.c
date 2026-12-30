#include "game.h"
#include "endurance.h"
#include "online_menu.h"

#define DIFFICULTY_OPTION       0x332C
#define HARD_DIFFICULTY         3
#define MAX_DIFFICULTY          4
void Ladder_SetOption(int option, int value);
int Ladder_GetOption(int option);
#define SetOptionNormally       Ladder_SetOption
#define GetOptionNormally       Ladder_GetOption
#define FindStringNormally      ((const char *(*)(void *strings, const char *key))0x00240370)

#define PAD_L1                  0x04
#define PAD_R1                  0x08

#define IMPOSSIBLE_ROUNDS       3
#define CPU_HEAL_PER_SECOND     1.5f
#define PLAYER_DRAIN_PER_SECOND 1.5f

int Endurance_Impossible;
int Endurance_ImpossibleWins;

static const char IMPOSSIBLE_ENDURANCE_LABEL[] = "IMPOSSIBLE ENDURANCE";
static const char IMPOSSIBLE_ARCADE_LABEL[] = "IMPOSSIBLE ARCADE";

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

const char *Endurance_FindString(void *strings, const char *key)
{
    if (Endurance_Impossible && key) {
        if (SameText(key, "endurance"))
            return IMPOSSIBLE_ENDURANCE_LABEL;
        if (SameText(key, "arcade_submenu_KOMBAT"))
            return IMPOSSIBLE_ARCADE_LABEL;
    }
#ifdef INPUT_ONLINE
    return OnlineMenu_Text(strings, key);
#else
    return FindStringNormally(strings, key);
#endif
}

int Endurance_Difficulty(void)
{
    return GetOptionNormally(DIFFICULTY_OPTION);
}

int Endurance_ToughAi(void)
{
    int mode = GetGameMode();
    if (mode == GAME_MODE_ENDURANCE)
        return Endurance_Impossible || Endurance_Difficulty() >= MAX_DIFFICULTY;
    return Endurance_Impossible && mode == GAME_MODE_ARCADE;
}

int Endurance_ImpossibleArcade(void)
{
    return Endurance_Impossible && GetGameMode() == GAME_MODE_ARCADE;
}

#define DIFFICULTY_TEXT         ((const char **)0x005A2178)
#define LANGUAGES               6

void Endurance_DifficultyText(void)
{
    static const char wont_survive[] = "YOU WON'T SURVIVE";
    static const char *normal[LANGUAGES];
    int i;

    for (i = 0; i < LANGUAGES; i++) {
        if (!normal[i])
            normal[i] = DIFFICULTY_TEXT[i];
        DIFFICULTY_TEXT[i] = Endurance_ImpossibleArcade() ? wont_survive : normal[i];
    }
}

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

static void Drift(Player *player, Player *cpu)
{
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

void Endurance_ImpossibleDrift(void)
{
    if (Endurance_ImpossibleRun() && endurance_run.player && endurance_run.cpu)
        Drift(endurance_run.player, endurance_run.cpu);
}

#define IS_CPU(fighter)             (*(volatile int *)((char *)(fighter) + 1036))

void Endurance_ImpossibleArcadeFight(void)
{
    Player *player = PLAYER_1, *cpu = PLAYER_2;

    if (!player->fighter || !cpu->fighter || !IS_CPU(player->fighter) == !IS_CPU(cpu->fighter))
        return;
    if (IS_CPU(player->fighter)) {
        player = PLAYER_2;
        cpu = PLAYER_1;
    }
    Drift(player, cpu);
    Endurance_WatchPlayer(player, cpu);
    Endurance_ReadPlayerMoves(player, cpu);
}

int Endurance_ImpossibleRoundsLeft(void)
{
    if (!Endurance_ImpossibleRun())
        return 0;
    return Endurance_ImpossibleWins + 1 < IMPOSSIBLE_ROUNDS;
}
