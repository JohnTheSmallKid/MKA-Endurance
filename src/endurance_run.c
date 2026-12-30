#include "game.h"
#include "endurance.h"
#include "restored.h"

static const unsigned char bosses[] = {
    ONAGA, GORO, KINTARO, MOLOCH, MOTARO, SHAO_KAHN, SHEEVA
};

#define BOSS_FREE_OPPONENTS     10
#define RANDOM_STAGE_COUNT      (STAGE_OUTWORLD_SPIRE + 1)
#define FINAL_BOSS              BLAZE
#define FINAL_BOSS_STAGE        STAGE_PYRAMID_TOP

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

int Ladder_StagesChosen(void);
int Ladder_RandomStage(void);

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
    if (character != KHAMELEON && IsCharacterLocked(character, 0, 0))
        return 0;
    if (count < BOSS_FREE_OPPONENTS && IsBoss(character))
        return 0;
    return !AlreadyPicked(character, count);
}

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

void Endurance_LoadCurrentOpponent(void)
{
    Player *cpu = endurance_run.cpu;
    int index = endurance_run.current_opponent;

    cpu->character = endurance_run.opponents[index];
    cpu->costume = 0;
    Restored_DressCpu((char *)cpu, Ladder_LookRoll());
    FixMatchingCostumes(endurance_run.player);
    SetupSideCharacter(cpu->side, cpu->character, cpu->costume);

    if (FORCED_STAGE == -1)
        FORCED_STAGE = endurance_run.stages[index];

    if (index == ENDURANCE_TOTAL_OPPONENTS - 1)
        GAME_FLAGS_1 |= GAME_BEATEN_FLAG;
}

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

    GAME_FLAGS_1 &= ~GAME_BEATEN_FLAG;

    BuildOpponentList(player->character);
    Endurance_LoadCurrentOpponent();

    Process_Start(FIGHT_PROCESS_CODE, FIGHT_START_PROCESS);
}

void Endurance_AfterMatchWon(int code, void (*arcade_ladder)(void))
{
    if (GetGameMode() != GAME_MODE_ENDURANCE) {
        Process_Start(code, arcade_ladder);
        return;
    }

    endurance_run.opponents_defeated++;
    endurance_run.current_opponent++;

    if (endurance_run.current_opponent >= ENDURANCE_TOTAL_OPPONENTS) {
        Process_Start(MAIN_MENU_PROCESS_CODE, MAIN_MENU_PROCESS);
        return;
    }

    Endurance_LoadCurrentOpponent();
    Process_Start(FIGHT_PROCESS_CODE, FIGHT_START_PROCESS);
}

int Endurance_IsSinglePlayerSelect(void)
{
    int mode = GetGameMode();

    Restored_ForgetKlassic();
    return mode == GAME_MODE_PRACTICE || mode == GAME_MODE_ENDURANCE;
}
