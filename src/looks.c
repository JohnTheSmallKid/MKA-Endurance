#include "restored.h"
#include "select_screen.h"

#define BO_RAI_CHO              2
#define KENSHI                  25
#define REPTILE                 46
#define LI_MEI                  31
#define LIU_KANG                32
#define RAIDEN                  43
#define SCORPION                48
#define SMOKE                   56
#define SUB_ZERO                59

#define MODEL_NORMAL            0

Look Restored_Looks[LOOK_COUNT] __attribute__((section(".data"))) = {
    { RAIDEN,   0, MODEL_NORMAL, "look_raiden_1.ssf" },
    { RAIDEN,   1, MODEL_NORMAL, "look_raiden_2.ssf" },
    { RAIDEN,   0, 1, "look_raiden_3.ssf" },
    { RAIDEN,   0, 1, "look_raiden_4.ssf" },
    { RAIDEN,   1, 2, "look_raiden_5.ssf" },
    { LIU_KANG, 1, 1, "look_liukang_1.ssf" },
    { SCORPION, 1, 1, "look_scorpion_1.ssf" },
    { SCORPION, 0, 2, "look_scorpion_2.ssf" },
    { LI_MEI,   1, 1, "look_limei_1.ssf" },
    { LI_MEI,   0, 2, "look_limei_2.ssf" },
    { SUB_ZERO, 1, 1, "look_subzero_1.ssf" },
    { KENSHI,   1, 1, "look_kenshi_1.ssf" },
    { BO_RAI_CHO, 1, 1, "look_boraicho_1.ssf" },
    { SCORPION, 0, 3, "look_scorpion_3.ssf" },
    { REPTILE,  1, 1, "look_reptile_1.ssf" },
    { SMOKE,    0, MODEL_NORMAL, "look_smoke_1.ssf" },
    { SMOKE,    1, MODEL_NORMAL, "look_smoke_2.ssf" },
    { LIU_KANG, 1, 2, "look_liukang_2.ssf" },
    { SUB_ZERO, 1, 2, "look_subzero_2.ssf" },
    { SCORPION, 0, 3, "look_scorpion_4.ssf" },
};

#define GHOST_NAME              "GHOST"
#define MONSTER_NAME            "MONSTER"
#define MONSTER_CALL            0x0008FF40

static int look_on[2];

static int SideOf(char *player)
{
    return player == PLAYER_2;
}

int Restored_LookOn(char *player)
{
    int look = look_on[SideOf(player)];

    if (look && Restored_Looks[look - 1].character == PLAYER_CHARACTER(player))
        return look;
    return 0;
}

void Restored_SetLook(char *player, int look)
{
    look_on[SideOf(player)] = (look > 0 && look <= LOOK_COUNT) ? look : 0;
}

static int ModelOf(int look)
{
    return look ? Restored_Looks[look - 1].model : MODEL_NORMAL;
}

static int FindLook(char *player, int after, int model)
{
    int look;

    for (look = after + 1; look <= LOOK_COUNT; look++)
        if (Restored_Looks[look - 1].character == PLAYER_CHARACTER(player) && ModelOf(look) == model)
            return look;
    return 0;
}

int Restored_NextModel(char *player)
{
    int model = ModelOf(Restored_LookOn(player));
    int next = FindLook(player, 0, model + 1);

    if (!next && model == MODEL_NORMAL)
        return 0;
    PLAYER_COSTUME(player) &= ~(ALT_COSTUME | ALT_PALETTE);
    Restored_SetLook(player, next);
    Restored_WearLook(player);
    return 1;
}

void Restored_NextColours(char *player)
{
    int look = Restored_LookOn(player);
    int model = ModelOf(look);
    int next = FindLook(player, look, model);

    if (next && look && model == MODEL_NORMAL)
        next = 0;
    if (!next && model != MODEL_NORMAL)
        next = FindLook(player, 0, model);
    Restored_SetLook(player, next);
    Restored_WearLook(player);
}

int Restored_HasOnePalette(char *player)
{
    int look = Restored_LookOn(player);

    return look == LOOK_RED_SMOKE || look == LOOK_GREEN_MONSTER;
}

void Restored_WearLook(char *player)
{
    int look = Restored_LookOn(player);

    if (ModelOf(look) == MODEL_NORMAL)
        return;
    if (Restored_Looks[look - 1].alt)
        PLAYER_COSTUME(player) |= ALT_COSTUME;
    else
        PLAYER_COSTUME(player) &= ~ALT_COSTUME;
}

void Restored_DressCpu(char *cpu, int roll)
{
    int looks = 0, i, look = 0;

    for (i = 0; i < LOOK_COUNT; i++)
        looks += Restored_Looks[i].character == PLAYER_CHARACTER(cpu);
    Restored_SetLook(cpu, 0);
    if (!looks)
        return;
    i = (roll & 127) % (looks + 1);
    if (!i)
        return;
    while (i)
        if (Restored_Looks[look++].character == PLAYER_CHARACTER(cpu))
            i--;
    PLAYER_COSTUME(cpu) &= ~(ALT_COSTUME | ALT_PALETTE);
    if (Restored_Looks[look - 1].alt)
        PLAYER_COSTUME(cpu) |= ALT_COSTUME;
    Restored_SetLook(cpu, look);
    if ((roll & 128) && !Restored_HasOnePalette(cpu))
        PLAYER_COSTUME(cpu) |= ALT_PALETTE;
}

void Restored_SelectFighterArchive(void *archive, char *player)
{
    int look = Restored_LookOn(player);

    if (look) {
        Restored_WearLook(player);
        if (Restored_Looks[look - 1].alt != (PLAYER_COSTUME(player) & ALT_COSTUME))
            look = FindLook(player, look, MODEL_NORMAL);
        archive = &Restored_Looks[look - 1].archive;
    }
    SelectArchive(archive);
}

void Restored_SelectSideArchive(void *archive, int side)
{
    Restored_SelectFighterArchive(archive, side ? PLAYER_2 : PLAYER_1);
}

#define SelectScreenName        ((const char *(*)(int side))0x0018A110)
#define MoveListName            ((const char *(*)(void))0x0026CD90)
#define MOVE_LIST_SIDE          (*(volatile int *)0x0064EB58)
#define WINNER                  (*(volatile int *)0x0064E100)
#define PLAYING_ONLINE          (*(volatile int *)0x00660084 & 1)
#define FormatText              ((int (*)(char *out, const char *format, const char *name))0x001DE4B0)

static const char *LookName(int look, const char *name)
{
    return IS_MONSTER(look) ? MONSTER_NAME : look == LOOK_GHOST ? GHOST_NAME : name;
}

const char *Restored_NameOf(char *player, const char *name)
{
    return LookName(Restored_LookOn(player), name);
}

const char *Restored_SelectScreenName(int side)
{
    const char *name = SelectScreenName(side);
    int look = look_on[side != 0];

    if (look && SELECT_SCREEN && Restored_Looks[look - 1].character == ON_CHARACTER(side))
        name = LookName(look, name);
    return name;
}

const char *Restored_MoveListName(void)
{
    return Restored_NameOf(MOVE_LIST_SIDE == 1 ? PLAYER_2 : PLAYER_1, MoveListName());
}

const char *Restored_BarName(int side, const char *name)
{
#ifdef INPUT_ONLINE
    const char *InputOnline_BarName(int player);
    const char *player_name = InputOnline_BarName(side);

    if (player_name)
        return player_name;
#endif
    if (PLAYING_ONLINE)
        return name;
    return Restored_NameOf(side ? PLAYER_2 : PLAYER_1, name);
}

int Restored_WinText(char *out, const char *format, const char *name)
{
    return FormatText(out, format, Restored_NameOf(WINNER == 2 ? PLAYER_2 : PLAYER_1, name));
}

int Restored_PickCall(char *player, int sound)
{
    int look = Restored_LookOn(player);

    return IS_MONSTER(look) ? MONSTER_CALL : sound;
}

#define BONE_LIST(body)         (*(unsigned int ***)((body) + 0x50))
#define BONE_COUNT(body)        (*(int *)((body) + 0x54))
#define BONE_ORIGINAL           (0x18 / 4)
#define BONE_NUMBER             (0x20 / 4)
#define BONE_NEXT_COPY          (0x30 / 4)
#define CLOTH_COPY              0xA000
#define MOST_IN_THE_GAME        4

#define MakeBones               ((void (*)(char *, int *))0x0015F370)

void Restored_MakeBones(char *body, int *names)
{
    unsigned int **bones, *copy, *bone;
    int i, j, count, copies = 0;

    MakeBones(body, names);
    bones = BONE_LIST(body);
    count = BONE_COUNT(body);
    for (i = 0; i < count; i++)
        if (bones[i] && (bones[i][BONE_NUMBER] & CLOTH_COPY) == CLOTH_COPY)
            copies++;
    if (copies <= MOST_IN_THE_GAME)
        return;

    for (i = 0; i < count; i++) {
        copy = bones[i];
        if (!copy || (copy[BONE_NUMBER] & CLOTH_COPY) != CLOTH_COPY || copy[BONE_ORIGINAL])
            continue;
        for (j = 0; j < count; j++) {
            bone = bones[j];
            if (!bone || (bone[BONE_NUMBER] & 0xFFFF) != (copy[BONE_NUMBER] & 0x7FFF))
                continue;
            copy[BONE_ORIGINAL] = (unsigned int)bone;
            copy[BONE_NEXT_COPY] = bone[BONE_NEXT_COPY];
            bone[BONE_NEXT_COPY] = (unsigned int)copy;
            break;
        }
    }
}
