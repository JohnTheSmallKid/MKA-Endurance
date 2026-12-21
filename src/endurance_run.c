/*
 * Setting up an Endurance run.
 *
 * From the Wii (mk7.dol):
 *   0x80251CE4  builds the opponent list   -> BuildOpponentList()
 *   0x802520B8  sets up the first fight    -> Endurance_StartRun()
 *
 * A run is 15 fights on one stage. 14 random opponents, then Blaze on
 * Pyramid Top as the final boss.
 */

#include "game.h"
#include "endurance.h"

/* The Wii won't give you these in the first 10 opponents (its list is at
 * 0x804989B0). Renumbered for PS2 since the Wii has one extra character. */
static const unsigned char bosses[] = {
    ONAGA, GORO, KINTARO, MOLOCH, MOTARO, SHAOKAHN, SHEEVA
};

#define BOSS_FREE_OPPONENTS     10
#define RANDOM_STAGE_COUNT      (STAGE_OUTWORLD_SPIRE + 1)   /* Wii picks from 0..20 */
#define FINAL_BOSS              BLAZE
#define FINAL_BOSS_STAGE        STAGE_PYRAMID_TOP            /* same stage PS2 arcade uses for Blaze */

EnduranceRun endurance_run;

static int IsBoss(int character)
{
    unsigned int i;
    for (i = 0; i < sizeof(bosses); i++) {
        if (bosses[i] == character)
            return 1;
    }
    return 0;
}

static int AlreadyPicked(int character, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        if (endurance_run.opponents[i] == character)
            return 1;
    }
    return 0;
}

int Ladder_StagesChosen(void);     /* ladder.c */
int Ladder_RandomStage(void);

/* the Wii's way, unless STAGES on the Gameplay screen says arenas or Konquest */
static int PickStage(void)
{
    int stage;
    if (Ladder_StagesChosen())
        return Ladder_RandomStage();
    do {
        stage = Random(RANDOM_STAGE_COUNT);
    } while (stage == STAGE_NIS_BACKGROUND || IsStageLocked(stage));
    return stage;
}

static int CanFace(int character, int player_character, int count)
{
    if (character == player_character || character == FINAL_BOSS)
        return 0;
    /* the game's lock check thinks everyone from 64 up is locked, Khameleon's always open */
    if (character != KHAMELEON && IsCharacterLocked(character, 0, 0))
        return 0;
    if (count < BOSS_FREE_OPPONENTS && IsBoss(character))
        return 0;
    return !AlreadyPicked(character, count);
}

/* Impossible with a Kreate-A-Fighter. Only bosses and super bosses, and
 * never the same one twice in a row since there's less bosses than fights */
static void BuildBossList(int stage)
{
    int count, character, last = -1;

    for (count = 0; count < ENDURANCE_RANDOM_OPPONENTS; count++) {
        do {
            character = bosses[Random(sizeof(bosses))];
        } while (character == last);
        last = character;
        endurance_run.opponents[count] = character;
        endurance_run.stages[count] = stage;
    }
    endurance_run.opponents[ENDURANCE_RANDOM_OPPONENTS] = FINAL_BOSS;
    endurance_run.stages[ENDURANCE_RANDOM_OPPONENTS] = FINAL_BOSS_STAGE;
}

static void BuildOpponentList(int player_character)
{
    int stage = PickStage();
    int count;

    if (Endurance_Impossible && player_character == CREATED_FIGHTER) {
        BuildBossList(stage);
        return;
    }

    for (count = 0; count < ENDURANCE_RANDOM_OPPONENTS; count++) {
        int character;
        do {
            /* 0..61 skips Kreate-A-Fighter and random, plus one more slot
             * for Khameleon like the Wii has */
            character = Random(CREATED_FIGHTER + 1);
            if (character == CREATED_FIGHTER)
                character = KHAMELEON;
        } while (!CanFace(character, player_character, count));

        endurance_run.opponents[count] = character;
        endurance_run.stages[count] = stage;
    }

    endurance_run.opponents[ENDURANCE_RANDOM_OPPONENTS] = FINAL_BOSS;
    endurance_run.stages[ENDURANCE_RANDOM_OPPONENTS] = FINAL_BOSS_STAGE;
}

/*
 * Picks which side is the CPU, same as PS2 arcade does it (0x00334B48).
 * Whatever side nobody joined on is the CPU. If both joined, P2 is.
 */
static void ChooseSides(Player **player, Player **cpu)
{
    if (PLAYER_1->join_state == 0) {
        *cpu = PLAYER_1;
        *player = PLAYER_2;
        PLAYER_1->side = 0;
    } else {
        *cpu = PLAYER_2;
        *player = PLAYER_1;
        PLAYER_2->side = 1;
        PLAYER_2->join_state = 0;
    }
}

/* Puts the current opponent in the CPU's slot and queues their stage. */
void Endurance_LoadCurrentOpponent(void)
{
    Player *cpu = endurance_run.cpu;
    int index = endurance_run.current_opponent;

    cpu->character = endurance_run.opponents[index];
    cpu->costume = 0;
    FixMatchingCostumes(endurance_run.player);
    SetupSideCharacter(cpu->side, cpu->character, cpu->costume);

    if (FORCED_STAGE == -1)             /* keep the stage you picked */
        FORCED_STAGE = endurance_run.stages[index];

    /* Beating Blaze plays your character's ending like arcade (the Wii does
     * this too). Sets the same "beaten on win" flag the arcade ladder sets
     * for its last fight. */
    if (index == ENDURANCE_TOTAL_OPPONENTS - 1)
        GAME_FLAGS_1 |= GAME_BEATEN_FLAG;
}

/*
 * Runs after character select instead of the arcade ladder when you're in
 * Endurance. Sets up the run and starts the first fight.
 */
void Endurance_StartRun(void)
{
    Player *player, *cpu;

    ChooseSides(&player, &cpu);
    endurance_run.player = player;
    endurance_run.cpu = cpu;
    endurance_run.current_opponent = 0;
    endurance_run.opponents_defeated = 0;
    Endurance_ImpossibleWins = 0;
    Endurance_HiddenFighter = 0;

    /* clear the beaten flag from last run, otherwise losing to Blaze and
     * continuing would keep it set */
    GAME_FLAGS_1 &= ~GAME_BEATEN_FLAG;

    BuildOpponentList(player->character);
    Endurance_LoadCurrentOpponent();

    Process_Start(FIGHT_PROCESS_CODE, FIGHT_START_PROCESS);
}

/*
 * Runs when a 1 player match ends and you won, instead of the game's "start
 * the next arcade fight" (0x0016A3A8, which does Process_Start(1, arcade
 * ladder) with these same args).
 *
 * The random opponents all come in mid fight (the drop-in, endurance_swap.c)
 * so this is really just for starting the Blaze fight on his stage.
 */
void Endurance_AfterMatchWon(int code, void (*arcade_ladder)(void))
{
    if (GetGameMode() != GAME_MODE_ENDURANCE) {
        Process_Start(code, arcade_ladder);     /* not Endurance, do the normal thing */
        return;
    }

    endurance_run.opponents_defeated++;
    endurance_run.current_opponent++;

    if (endurance_run.current_opponent >= ENDURANCE_TOTAL_OPPONENTS) {
        /* Shouldn't get here. Beating Blaze sets the game beaten flag (see
         * Endurance_LoadCurrentOpponent) so the fight loop plays the ending
         * before this ever runs. Leaving it in just in case. */
        Process_Start(MAIN_MENU_PROCESS_CODE, MAIN_MENU_PROCESS);
        return;
    }

    Endurance_LoadCurrentOpponent();
    Process_Start(FIGHT_PROCESS_CODE, FIGHT_START_PROCESS);
}

/* Practice and Endurance both only have one player at character select. The
 * Wii treats them the same there (mk7.dol 0x800CD748). */
int Endurance_IsSinglePlayerSelect(void)
{
    int mode = GetGameMode();
    return mode == GAME_MODE_PRACTICE || mode == GAME_MODE_ENDURANCE;
}
