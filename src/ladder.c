/*
 * Arcade ladders: the PS2's, the Wii's or random, and which stages they
 * (and Endurance) pick from.
 *
 * Two rows on Options > Gameplay (added to its screen):
 *   LADDER  PS2 / WII / RANDOM
 *           PS2 is this game's 19 ladders, WII is the Wii version's 21 (two
 *           only it has, Khameleon on three), RANDOM rolls the fighters, the
 *           stages and what everyone's wearing
 *   STAGES  ALL / ARENAS / KONQUEST
 *           on PS2 and WII ladders ALL keeps their stages, the other two
 *           keep the fighters and roll new stages out of that list
 * Random ladders were MKAHook's idea first (ermaccer), this is my own take.
 *
 * How the game does ladders: 0x00334700 picks one of 19 (pointers at
 * 0x005E5630) and keeps a pointer to it at gp-0x535C. A ladder is 8 rungs of
 * {stage, stage if locked, fighter, fighter if locked}, the last one is
 * always Blaze on Pyramid Top. The ladder screen (0x00334A70) and the end of
 * every fight (0x00334540) read the rungs from that pointer, so ours is just
 * 8 rungs of our own and the pointer aimed at them.
 *
 * The rows: the gameplay settings are ids 13100-13107 through the options
 * screen's get (0x002F3880 -> 0x00294E90) and set (0x002F34B0 ->
 * 0x00294D50). 13102 and 13104 are unused (get gives 0, set ignores them),
 * so they're ours. The words under a row come from 0x002F2AB0 by list id,
 * ours are 0x33F9 and 0x33FA. Kept in the mod's settings word (settings.c)
 * so they save with the profile.
 */

#include "game.h"
#undef IsCharacterLocked          /* restored.h has the same one */
#include "restored.h"

int Settings_Field(unsigned int mask, int shift);
void Settings_SetField(unsigned int mask, int shift, int value);

/* ---- addresses ------------------------------------------------------------ */

typedef struct {
    int stage;
    int stage_if_locked;
    int character;
    int character_if_locked;
} LadderRung;

#define CURRENT_LADDER          (*(const LadderRung **)0x0064ED94)  /* gp-0x535C */
#define LADDER_RUNG             (*(volatile int *)0x0064ED8C)       /* gp-0x5364 */
#define LADDER_LAST_FIGHTER     (*(volatile int *)0x0064ED90)       /* gp-0x5360 */
#define LADDER_NUMBER           (*(volatile int *)0x0064CC84)       /* gp-0x746C */
#define LADDER_TIME             (*(volatile int *)0x006602E8)
#define GAME_MODE               (*(volatile int *)0x0064DEA4)       /* gp-0x624C, what GetGameMode reads */
#define MODE_17                 17                                  /* the ladder screen sets its own ladder in this one */
#define PS2_LADDERS             ((const LadderRung **)0x005E5630)
#define PS2_LADDER_COUNT        19
#define DrawLadderHeads         ((void (*)(void))0x00335AC0)

#define GameplayGet             ((int (*)(int id))0x00294E90)
#define GameplaySet             ((void (*)(int id, int value))0x00294D50)
#define GameplayDefaults        ((void (*)(void))0x00294CD0)
#define OptionWords             ((int (*)(void *screen, int id, const char ***words))0x002F2AB0)

#define SIDE_1                  ((char *)0x0066012C)    /* game.h's PLAYER_1 / PLAYER_2, as bytes */
#define SIDE_2                  ((char *)0x00660174)
#define SIDE_COSTUME(p)         (*(volatile unsigned char *)((p) + 0x14))
#define SIDE_CHARACTER(p)       (*(volatile int *)((p) + 0x2C))
#define ALT_COSTUME             0x01                    /* same bits as palettes.c */
#define ALT_PALETTE             0x02

/* ---- the settings --------------------------------------------------------- */

#define SETTING_LADDER          0x00C0
#define LADDER_SHIFT            6
#define SETTING_STAGES          0x0030
#define STAGES_SHIFT            4
#define OPTION_LADDER           13102
#define OPTION_STAGES           13104
#define WORDS_LADDER            0x33F9
#define WORDS_STAGES            0x33FA

enum { LADDER_PS2, LADDER_WII, LADDER_RANDOM, LADDER_CHOICES };
enum { STAGES_ALL, STAGES_ARENAS, STAGES_KONQUEST, STAGE_CHOICES };

static const char *ladder_words[] = { "PS2", "WII", "RANDOM" };
static const char *stages_words[] = { "ALL", "ARENAS", "KONQUEST" };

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

/* ---- what goes on a ladder ------------------------------------------------ */

#define RUNGS                   8
#define SUB_BOSS_RUNG           6           /* Kintaro and co on the game's own */

/* the stage select list minus the cutscene backdrop (4), plus ours */
static const unsigned char arenas[] = {
    STAGE_SUBWAY, STAGE_PRISON, STAGE_ARMORY, STAGE_BELLTOWER, STAGE_GOROS_LAIR,
    STAGE_BATTLE_ARENA, STAGE_WASTELANDS, STAGE_REPTILES_LAIR, STAGE_HELL,
    STAGE_LUMBERMILL, STAGE_PYRAMID_TOP, STAGE_SKY_TEMPLE, STAGE_FALLING_CLIFF,
    STAGE_HELLS_FOUNDRY, STAGE_NETHERBELLY, STAGE_METEOR_STORM, STAGE_FIREWELL,
    STAGE_SOUL_CHAMBER, STAGE_EVIL_TOWER, STAGE_OUTWORLD_SPIRE, STAGE_NEXUS, STAGE_PIT
};
static const unsigned char konquest[] = {
    26, 27, 28, STAGE_MONOLITH_OF_DELIA, 30, 31, 32, 33, 34, STAGE_MONOLITH_OF_ARGUS,
    37, 38, 39, 40, 41, 42
};
static const unsigned char sub_bosses[] = { ONAGA, GORO, KINTARO, MOLOCH, MOTARO, SHAOKAHN, SHEEVA };

/*
 * The Wii's ladders, out of its mk7.elf (pointers at 0x804AA0B0, same rungs,
 * big endian). The Wii has Khameleon in alphabetical order at 26 so everyone
 * from 26 up is one higher there, they're moved down already. Stages are
 * numbered the same on both. Bytes to save space, spread out when picked
 */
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
static int ladder_is_random;
static int fresh_pick;          /* the game picked one, nobody's seen it yet */

/* ---- dice ------------------------------------------------------------------ */

/*
 * The game's Random (0x00185C30) is a Mersenne Twister seeded with the same
 * number every boot, so its first ladder is always the same one (MKAHook's
 * random ladders run into that). Ours is a xorshift shaken off the CPU's
 * cycle counter every time it's used, which depends on how long you sat in
 * the menus.
 */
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

/* ---- stages ---------------------------------------------------------------- */

/* Endurance keeps its own pick (the Wii's 21 arenas) unless STAGES is set */
int Ladder_StagesChosen(void)
{
    return StageChoice() != STAGES_ALL;
}

/* a random unlocked stage out of whatever STAGES says (Endurance uses it too) */
int Ladder_RandomStage(void)
{
    int choice = StageChoice(), tries, stage;

    ShakeDice();
    for (tries = 0; tries < 200; tries++) {
        if (choice == STAGES_ARENAS)
            stage = arenas[Roll(sizeof(arenas))];
        else if (choice == STAGES_KONQUEST)
            stage = konquest[Roll(sizeof(konquest))];
        else if (Roll(sizeof(arenas) + sizeof(konquest)) < sizeof(arenas))
            stage = arenas[Roll(sizeof(arenas))];
        else
            stage = konquest[Roll(sizeof(konquest))];
        if (!IsStageLocked(stage))
            return stage;
    }
    return STAGE_SUBWAY;
}

/* ---- building a ladder ----------------------------------------------------- */

static int IsSubBoss(int character)
{
    unsigned int i;
    for (i = 0; i < sizeof(sub_bosses); i++)
        if (sub_bosses[i] == character)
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
    /* the lock check calls everyone from 64 up locked, Khameleon included */
    return character == KHAMELEON || !IsCharacterLocked(character, 0, 5);
}

/* bosses and Khameleon have no alternate costume in their files, so they
 * only get the palette roll */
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
            character = sub_bosses[Roll(sizeof(sub_bosses))];
        } else {
            /* 0..61 is everyone but the Kreate-A-Fighter and random, plus
             * one more slot for Khameleon */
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

    for (rung = 0; rung < RUNGS - 1; rung++) {
        int character = RollFighter(rung);
        our_ladder[rung].character = our_ladder[rung].character_if_locked = character;
        our_ladder[rung].stage = our_ladder[rung].stage_if_locked = Ladder_RandomStage();
        our_costumes[rung] = RollCostume(character);
    }
    our_ladder[RUNGS - 1] = ps2[RUNGS - 1];          /* Blaze, where he always is */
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

/* same fighters, new stages out of STAGES (not Blaze's) */
static void Restage(const LadderRung *ladder)
{
    int rung;
    for (rung = 0; rung < RUNGS; rung++)
        our_ladder[rung] = ladder[rung];
    for (rung = 0; rung < RUNGS - 1; rung++)
        our_ladder[rung].stage = our_ladder[rung].stage_if_locked = Ladder_RandomStage();
}

/* ---- picking ---------------------------------------------------------------- */

/*
 * Every place the game picks a ladder (0x00155368, 0x001679B4, 0x00167A08,
 * 0x0018DA0C) comes here instead of 0x00334700. That one's tiny (first rung,
 * clear the ladder time, one of the 19 at random) so it's just done here.
 * Going around it on purpose: MKAHook does its own ladders by hooking it, so
 * this way these settings decide the ladder with or without the plugin.
 */
void Ladder_Pick(void)
{
    int number = Random(PS2_LADDER_COUNT);

    fresh_pick = 1;
    LADDER_LAST_FIGHTER = -1;
    LADDER_TIME = 0;
    LADDER_RUNG = 0;
    LADDER_NUMBER = number;
    CURRENT_LADDER = PS2_LADDERS[number];

    ShakeDice();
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

/* The ladder's head for a fighter, instead of 0x00189C50 (the picture of
 * their first cell on the select grid). Khameleon has the first of the two
 * Kreate-a-Fighter cells now, and the ladder art doesn't have the other one's
 * picture (HEAD_KAP_B), so they'd get the box's default, Sareena. */
const char *Ladder_HeadName(int character)
{
    if (character == CREATED_FIGHTER)
        return "HEAD_KAP";
    return ((const char *(*)(int))0x00189C50)(character);
}

/*
 * The game picks the next ladder when you leave the arcade (and once at
 * boot), not when you start one, so after changing LADDER or STAGES the
 * first run still had the old ones. The ladder screen draws its heads
 * through here (0x00335AC0, called at 0x00334CCC): the first time a picked
 * ladder gets shown it's picked again right then. A continue after a loss
 * doesn't re-pick, nothing picked in between.
 */
void Ladder_Heads(void)
{
    if (fresh_pick && LADDER_RUNG == 0 && GAME_MODE != MODE_17) {
        Ladder_Pick();
        fresh_pick = 0;
    }
    DrawLadderHeads();
}

/*
 * The ladder screen puts the rung's fighter on the CPU's side, clears its
 * costume and calls the mirror match fix with the player's side (0x00334F44,
 * here instead of Restored_FixMatchingCostumes). On a random ladder the CPU
 * gets dressed after. Same fighter in the same look as you, they get the
 * other palette like the game does.
 */
void Ladder_FixCostumes(char *player)
{
    char *cpu = (player == SIDE_1) ? SIDE_2 : SIDE_1;
    int rung = LADDER_RUNG;

    Restored_FixMatchingCostumes(player);
    if (!ladder_is_random || CURRENT_LADDER != our_ladder || rung < 0 || rung >= RUNGS - 1)
        return;
    SIDE_COSTUME(cpu) = (SIDE_COSTUME(cpu) & ~(ALT_COSTUME | ALT_PALETTE)) | our_costumes[rung];
    if (SIDE_CHARACTER(cpu) == SIDE_CHARACTER(player) && SIDE_COSTUME(cpu) == SIDE_COSTUME(player))
        SIDE_COSTUME(cpu) ^= ALT_PALETTE;
}

/* ---- the Gameplay rows -------------------------------------------------------- */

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

/* Square on the Gameplay page: the game's defaults plus ours */
void Ladder_Defaults(void)
{
    GameplayDefaults();
    Settings_SetField(SETTING_LADDER, LADDER_SHIFT, LADDER_PS2);
    Settings_SetField(SETTING_STAGES, STAGES_SHIFT, STAGES_ALL);
}

/* the words under each row. Static is fine, the free that goes with this
 * (0x002F2700) only frees the game's own lists */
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
    return OptionWords(screen, id, words);
}
