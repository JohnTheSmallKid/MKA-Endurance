#include "game.h"
#include "language.h"
#include "settings.h"
#include "restored.h"

void Endurance_DifficultyText(void);

typedef struct {
    int stage;
    int stage_if_locked;
    int character;
    int character_if_locked;
} LadderRung;

#define CURRENT_LADDER          (*(const LadderRung **)0x0064ED94)
#define LADDER_RUNG             (*(volatile int *)0x0064ED8C)
#define LADDER_LAST_FIGHTER     (*(volatile int *)0x0064ED90)
#define LADDER_NUMBER           (*(volatile int *)0x0064CC84)
#define LADDER_TIME             (*(volatile int *)0x006602E8)
#define GAME_MODE               (*(volatile int *)0x0064DEA4)
#define MODE_17                 17
#define PS2_LADDERS             ((const LadderRung **)0x005E5630)
#define PS2_LADDER_COUNT        19
#define DrawLadderHeads         ((void (*)(void))0x00335AC0)

#define GameplayGet             ((int (*)(int id))0x00294E90)
#define GameplaySet             ((void (*)(int id, int value))0x00294D50)
#define GameplayDefaults        ((void (*)(void))0x00294CD0)
#define OptionWords             ((int (*)(void *screen, int id, const char ***words))0x002F2AB0)

#define SIDE_1                  ((char *)0x0066012C)
#define SIDE_2                  ((char *)0x00660174)
#define SIDE_COSTUME(p)         (*(volatile unsigned char *)((p) + 0x14))
#define SIDE_CHARACTER(p)       (*(volatile int *)((p) + 0x2C))

#define SETTING_LADDER          0x00C0
#define LADDER_SHIFT            6
#define SETTING_STAGES          0x0030
#define STAGES_SHIFT            4
#define OPTION_LADDER           13102
#define OPTION_STAGES           13104
#define WORDS_LADDER            0x33F9
#define WORDS_STAGES            0x33FA
#define WORDS_LANGUAGE          0x33FB

enum { LADDER_PS2, LADDER_WII, LADDER_RANDOM, LADDER_CHOICES };
enum { STAGES_ALL, STAGES_ARENAS, STAGES_KONQUEST, STAGE_CHOICES };

static const char *ladder_words[] = { "PS2", "WII", "RANDOM" };
static const char *stages_words[] = { "ALL", "ARENAS", "KONQUEST" };
static const char *language_words[LANGUAGE_CHOICES] = { "ENGLISH", "ESPA\321OL", "DEUTSCH", "FRAN\307AIS", "ITALIANO", "PORTUGU\312S" };

static int LadderChoice(void)
{
    int choice = Settings_Field(SETTING_LADDER, LADDER_SHIFT);
    return choice < LADDER_CHOICES ? choice : LADDER_PS2;
}

static int StageChoice(void)
{
    int choice = Settings_Field(SETTING_STAGES, STAGES_SHIFT);
    return choice < STAGE_CHOICES ? choice : STAGES_ALL;
}

#define RUNGS                   8
#define SUB_BOSS_RUNG           6

static const unsigned char arenas[] = {
    STAGE_SUBWAY, STAGE_PRISON, STAGE_ARMORY, STAGE_BELLTOWER, STAGE_GOROS_LAIR,
    STAGE_BATTLE_ARENA, STAGE_WASTELANDS, STAGE_REPTILES_LAIR, STAGE_HELL,
    STAGE_LUMBERMILL, STAGE_PYRAMID_TOP, STAGE_SKY_TEMPLE, STAGE_FALLING_CLIFF,
    STAGE_HELLS_FOUNDRY, STAGE_NETHERBELLY, STAGE_METEOR_STORM, STAGE_FIREWELL,
    STAGE_SOUL_CHAMBER, STAGE_EVIL_TOWER, STAGE_OUTWORLD_SPIRE, STAGE_NEXUS, STAGE_PIT,
    STAGE_COURTYARD, STAGE_KUATAN, STAGE_WU_SHI, STAGE_LAVA_SHRINE, STAGE_MOLOCH_LAIR,
    STAGE_LOST_TOMB, STAGE_LIVING_FOREST, STAGE_PORTAL, STAGE_FORTRESS, STAGE_DEAD_POOL,
    STAGE_YIN_YANG, STAGE_SPIKE_ROOM
};
static const unsigned char konquest[] = {
    26, 27, 28, STAGE_MONOLITH_OF_DELIA, 30, 31, 32, 33, 34, STAGE_MONOLITH_OF_ARGUS,
    37, 38, 39, 40, 41, 42, STAGE_FROST_ROOM
};
static const unsigned char big_fighters[] = { ONAGA, GORO, KINTARO, MOLOCH, MOTARO, SHAO_KAHN, SHEEVA };

#define WII_LADDER_COUNT        21
static const unsigned char wii_ladders[WII_LADDER_COUNT][RUNGS][4] = {
    { {18,18,14,48}, {0,0,52,59}, {2,2,58,48}, {20,3,47,59}, {6,6,44,59}, {12,10,45,48}, {1,1,26,48}, {11,11,3,3} },
    { {2,2,58,48}, {19,7,53,59}, {6,6,44,59}, {5,5,23,48}, {3,3,20,59}, {20,9,45,48}, {5,5,51,48}, {11,11,3,3} },
    { {5,5,48,48}, {20,0,53,59}, {18,18,49,48}, {17,3,20,59}, {6,6,44,59}, {13,7,45,48}, {1,1,26,48}, {11,11,3,3} },
    { {19,2,19,48}, {1,1,13,48}, {5,5,27,48}, {0,0,0,59}, {12,9,47,59}, {17,8,35,48}, {3,3,52,48}, {11,11,3,3} },
    { {14,6,14,48}, {19,1,1,48}, {5,5,60,48}, {16,0,9,59}, {8,8,25,59}, {15,2,47,59}, {7,7,37,59}, {11,11,3,3} },
    { {9,9,44,48}, {5,5,41,48}, {14,18,59,59}, {10,10,56,59}, {0,0,48,59}, {12,2,55,48}, {8,8,10,48}, {11,11,3,3} },
    { {9,9,2,48}, {18,18,8,48}, {12,2,KHAMELEON,48}, {8,8,4,59}, {7,7,16,59}, {6,6,29,59}, {10,10,15,48}, {11,11,3,3} },
    { {8,8,17,48}, {16,10,22,48}, {3,3,31,59}, {7,7,27,59}, {9,9,55,59}, {12,1,25,48}, {15,2,10,59}, {11,11,3,3} },
    { {1,1,43,48}, {13,0,39,48}, {8,8,40,48}, {18,18,5,59}, {17,9,52,59}, {6,6,22,59}, {15,10,51,59}, {11,11,3,3} },
    { {19,1,1,48}, {17,9,KHAMELEON,48}, {8,8,9,59}, {13,5,40,48}, {12,2,23,59}, {18,18,52,59}, {6,6,38,59}, {11,11,3,3} },
    { {6,6,22,59}, {13,9,40,48}, {14,5,21,48}, {8,8,52,59}, {16,7,13,48}, {2,2,32,48}, {0,0,37,48}, {11,11,3,3} },
    { {1,1,59,59}, {0,0,4,48}, {3,3,24,59}, {5,5,43,48}, {6,6,48,59}, {12,10,34,57}, {14,7,51,59}, {11,11,3,3} },
    { {10,10,0,48}, {15,0,57,59}, {13,5,60,48}, {7,7,19,59}, {9,9,28,59}, {6,6,35,59}, {2,2,15,48}, {11,11,3,3} },
    { {1,1,30,48}, {5,5,46,48}, {0,0,50,59}, {8,8,41,59}, {15,2,1,59}, {7,7,61,59}, {10,10,10,59}, {11,11,3,3} },
    { {5,5,49,48}, {1,1,6,48}, {0,0,56,59}, {2,2,5,48}, {3,3,11,59}, {13,7,7,48}, {6,6,38,59}, {11,11,3,3} },
    { {2,2,8,48}, {1,1,18,48}, {5,5,12,48}, {0,0,36,59}, {3,3,17,59}, {14,8,34,48}, {10,10,37,59}, {11,11,3,3} },
    { {9,9,29,48}, {15,10,39,48}, {12,2,16,48}, {7,7,54,59}, {6,6,42,59}, {3,3,61,59}, {14,1,38,59}, {11,11,3,3} },
    { {1,1,21,48}, {16,5,33,48}, {3,3,44,59}, {10,10,46,48}, {0,0,43,59}, {12,18,50,59}, {2,2,15,48}, {11,11,3,3} },
    { {18,18,48,48}, {0,0,53,59}, {2,2,49,48}, {3,3,20,59}, {6,6,44,59}, {13,7,45,48}, {1,1,26,48}, {11,11,3,3} },
    { {5,5,28,48}, {17,2,35,48}, {6,6,55,59}, {3,3,19,59}, {1,1,60,59}, {18,18,47,48}, {20,7,KHAMELEON,48}, {11,11,3,3} },
    { {19,18,5,48}, {1,6,56,59}, {15,5,41,48}, {20,2,12,48}, {8,8,46,59}, {16,1,59,59}, {9,9,48,48}, {11,11,3,3} },
};

static LadderRung our_ladder[RUNGS];
static unsigned char our_costumes[RUNGS];
static unsigned char our_looks[RUNGS];
static int ladder_is_random;
static int fresh_pick;

static unsigned int dice;

static unsigned int CycleCount(void)
{
    unsigned int count;
    __asm__ volatile("mfc0 %0, $9" : "=r"(count));
    return count;
}

static void ShakeDice(void)
{
    dice ^= CycleCount() * 2654435761u;
    if (!dice)
        dice = 0x1F123BB5;
}

static int Roll(int limit)
{
    dice ^= dice << 13;
    dice ^= dice >> 17;
    dice ^= dice << 5;
    return (int)(((dice >> 16) * (unsigned int)limit) >> 16);
}

int Ladder_StagesChosen(void)
{
    return StageChoice() != STAGES_ALL;
}

static int StageUses(int stage, int rungs)
{
    int i, uses = rungs && our_ladder[RUNGS - 1].stage == stage;
    for (i = 0; i < rungs; i++)
        uses += our_ladder[i].stage == stage;
    return uses;
}

#define ROLLS                   256

static int StageForRung(int rungs)
{
    int choice = StageChoice(), tries, stage, most = 0;

    ShakeDice();
    for (tries = 1; tries < ROLLS * (RUNGS + 1); tries++) {
        if (tries % ROLLS == 0) {
            if (choice != STAGES_ALL)
                choice = STAGES_ALL;
            else
                most++;
        }
        stage = Roll(choice == STAGES_ALL ? sizeof(arenas) + sizeof(konquest) :
                     choice == STAGES_ARENAS ? sizeof(arenas) : sizeof(konquest));
        if (choice == STAGES_KONQUEST)
            stage = konquest[stage];
        else if (stage < (int)sizeof(arenas))
            stage = arenas[stage];
        else
            stage = konquest[stage - sizeof(arenas)];
        if (IsStageLocked(stage) || StageUses(stage, rungs) > most)
            continue;
        if (rungs && our_ladder[rungs - 1].stage == stage && most < RUNGS - 2)
            continue;
        return stage;
    }
    return STAGE_SUBWAY;
}

int Ladder_LookRoll(void)
{
    ShakeDice();
    return Roll(256);
}

int Ladder_RandomStage(void)
{
    return StageForRung(0);
}

static int IsSubBoss(int character)
{
    unsigned int i;
    for (i = 0; i < sizeof(big_fighters); i++)
        if (big_fighters[i] == character)
            return 1;
    return 0;
}

static int AlreadyOn(int character, int rungs)
{
    int i;
    for (i = 0; i < rungs; i++)
        if (our_ladder[i].character == character)
            return 1;
    return 0;
}

static int Unlocked(int character)
{
    return character == KHAMELEON || !IsCharacterLocked(character, 0, 5);
}

static int RollCostume(int character)
{
    int costume = Roll(4);
    if (character == KHAMELEON || character == BLAZE || IsSubBoss(character))
        costume &= ALT_PALETTE;
    return costume;
}

static int RollFighter(int rung)
{
    int character = 0, tries;

    for (tries = 0; tries < 500; tries++) {
        if (rung == SUB_BOSS_RUNG) {
            character = big_fighters[Roll(sizeof(big_fighters))];
        } else {
            character = Roll(CREATED_FIGHTER + 1);
            if (character == CREATED_FIGHTER)
                character = KHAMELEON;
            if (character == BLAZE || IsSubBoss(character))
                continue;
        }
        if (Unlocked(character) && !AlreadyOn(character, rung))
            break;
    }
    return character;
}

static void BuildRandomLadder(const LadderRung *ps2)
{
    int rung;

    our_ladder[RUNGS - 1] = ps2[RUNGS - 1];
    for (rung = 0; rung < RUNGS - 1; rung++) {
        int character = RollFighter(rung);
        our_ladder[rung].character = our_ladder[rung].character_if_locked = character;
        our_ladder[rung].stage = our_ladder[rung].stage_if_locked = StageForRung(rung);
        our_costumes[rung] = RollCostume(character);
    }
}

static void CopyWiiLadder(int number)
{
    int rung;
    for (rung = 0; rung < RUNGS; rung++) {
        our_ladder[rung].stage = wii_ladders[number][rung][0];
        our_ladder[rung].stage_if_locked = wii_ladders[number][rung][1];
        our_ladder[rung].character = wii_ladders[number][rung][2];
        our_ladder[rung].character_if_locked = wii_ladders[number][rung][3];
    }
}

static void Restage(const LadderRung *ladder)
{
    int rung;
    for (rung = 0; rung < RUNGS; rung++)
        our_ladder[rung] = ladder[rung];
    for (rung = 0; rung < RUNGS - 1; rung++)
        our_ladder[rung].stage = our_ladder[rung].stage_if_locked = StageForRung(rung);
}

void Ladder_Pick(void)
{
    int number = Random(PS2_LADDER_COUNT), rung;

    fresh_pick = 1;
    LADDER_LAST_FIGHTER = -1;
    LADDER_TIME = 0;
    LADDER_RUNG = 0;
    LADDER_NUMBER = number;
    CURRENT_LADDER = PS2_LADDERS[number];

    ShakeDice();
    for (rung = 0; rung < RUNGS; rung++)
        our_looks[rung] = Roll(256);
    ladder_is_random = LadderChoice() == LADDER_RANDOM;
    if (ladder_is_random) {
        BuildRandomLadder(CURRENT_LADDER);
        CURRENT_LADDER = our_ladder;
        return;
    }
    if (LadderChoice() == LADDER_WII) {
        CopyWiiLadder(Roll(WII_LADDER_COUNT));
        CURRENT_LADDER = our_ladder;
    }
    if (Ladder_StagesChosen()) {
        Restage(CURRENT_LADDER);
        CURRENT_LADDER = our_ladder;
    }
}

const char *Ladder_HeadName(int character)
{
    if (character == CREATED_FIGHTER)
        return "HEAD_KAP";
    return ((const char *(*)(int))0x00189C50)(character);
}

void Ladder_Heads(void)
{
    if (fresh_pick && LADDER_RUNG == 0 && GAME_MODE != MODE_17) {
        Ladder_Pick();
        fresh_pick = 0;
    }
    Endurance_DifficultyText();
    DrawLadderHeads();
}

void Ladder_FixCostumes(char *player)
{
    char *cpu = (player == SIDE_1) ? SIDE_2 : SIDE_1;
    int rung = LADDER_RUNG;

    Restored_SetLook(cpu, 0);
    Restored_ForgetPick(cpu);
    if (GAME_MODE != MODE_17)
        SIDE_COSTUME(cpu) &= ~(ALT_COSTUME | ALT_PALETTE);
    Restored_FixMatchingCostumes(player);
    if (rung < 0 || rung >= RUNGS - 1 || GAME_MODE == MODE_17)
        return;
    if (ladder_is_random && CURRENT_LADDER == our_ladder) {
        SIDE_COSTUME(cpu) = (SIDE_COSTUME(cpu) & ~(ALT_COSTUME | ALT_PALETTE)) | our_costumes[rung];
        Restored_DressCpu(cpu, our_looks[rung]);
    }
    if (Restored_LookOn(cpu) == Restored_LookOn(player) && SIDE_CHARACTER(cpu) == SIDE_CHARACTER(player) && SIDE_COSTUME(cpu) == SIDE_COSTUME(player))
        SIDE_COSTUME(cpu) ^= ALT_PALETTE;
}

int Ladder_GetOption(int id)
{
    if (id == OPTION_LADDER)
        return LadderChoice();
    if (id == OPTION_STAGES)
        return StageChoice();
    return GameplayGet(id);
}

void Ladder_SetOption(int id, int value)
{
    if (id == OPTION_LADDER) {
        if (value >= 0 && value < LADDER_CHOICES)
            Settings_SetField(SETTING_LADDER, LADDER_SHIFT, value);
    } else if (id == OPTION_STAGES) {
        if (value >= 0 && value < STAGE_CHOICES)
            Settings_SetField(SETTING_STAGES, STAGES_SHIFT, value);
    } else {
        GameplaySet(id, value);
    }
}

void Ladder_Defaults(void)
{
    GameplayDefaults();
    Settings_SetField(SETTING_LADDER, LADDER_SHIFT, LADDER_PS2);
    Settings_SetField(SETTING_STAGES, STAGES_SHIFT, STAGES_ALL);
}

int Ladder_OptionWords(void *screen, int id, const char ***words)
{
    if (id == WORDS_LADDER) {
        *words = ladder_words;
        return LADDER_CHOICES;
    }
    if (id == WORDS_STAGES) {
        *words = stages_words;
        return STAGE_CHOICES;
    }
    if (id == WORDS_LANGUAGE) {
        *words = language_words;
        return LANGUAGE_CHOICES;
    }
    return OptionWords(screen, id, words);
}
