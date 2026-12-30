#include "restored.h"
#include "select_screen.h"

#define SelectSideNormally      ((int (*)(char *player))0x0018CD80)
#define FixMatchingCostumes     ((void (*)(char *player))0x0018A380)
#define AfterSelect             ((void (*)(void))0x00163BA0)
#define SetUpSides              ((void (*)(void))0x0018C8F0)
#define PlaySound               ((void (*)(int id))0x0012BF10)
#define RefreshScreenText       ((void (*)(void))0x002F15E0)
#define PRACTICE                4

#define PLAYER_PAD(p)           (*(volatile int *)((p) + 0x00))
#define PLAYER_JOIN(p)          (*(volatile int *)((p) + 0x08))
#define CHOOSING                1

#define PAD_CIRCLE              0x20
#define PAD_L2                  0x01

#define SendMessage             ((void (*)(int id, int *message))0x00341BE0)
#define PickArrived             ((void (*)(int *message))0x001894F0)
#define PICK_SIDE               0
#define PICK_FLAGS              5
#define PICK_PALETTE            0x04
#define PICK_LOOK_SHIFT         3
#define PICK_LOOK_MASK          0x1F
#define RANDOM                  63
#define NOBODY                  (-1)

#define SHOWN_CHARACTER(side)   (*(volatile int *)(SELECT_SCREEN + ((side) ? 76 : 32)))

static const int CURSOR_SOUND[2] = { 75035, 75036 };

static unsigned int circle_was_held[2];
static unsigned int l2_was_held[2];
static int picked[2] = { NOBODY, NOBODY };
static int look_came_in[2];

static int HasAltPalette(char *player)
{
    return (PLAYER_COSTUME(player) & ALT_PALETTE) != 0;
}

static int PadPicking(char *player)
{
    return PLAYER_PAD(GetGameMode() == PRACTICE ? PLAYER_1 : player);
}

void Restored_SelectOpens(void)
{
    SetUpSides();
    picked[0] = picked[1] = NOBODY;
    Restored_SetLook(PLAYER_1, 0);
    Restored_SetLook(PLAYER_2, 0);
}

void Restored_ForgetPick(char *player)
{
    picked[player == PLAYER_2] = NOBODY;
}

int Restored_SelectSide(char *player)
{
    int side = (player == PLAYER_2);
    int pad = PadPicking(player);
    unsigned int held;

    if (picked[side] != NOBODY && HasAltPalette(player) != picked[side])
        picked[side] = NOBODY;
    if (pad < 0 || pad > 1 || !SELECT_SCREEN)
        return SelectSideNormally(player);

    held = PAD_HELD(pad) & PAD_CIRCLE;
    if (held && !circle_was_held[side] && PLAYER_JOIN(player) == CHOOSING &&
        ON_CHARACTER(side) != RANDOM && ON_CHARACTER(side) == PLAYER_CHARACTER(player)) {
        int single = Restored_HasOnePalette(player);

        if (single || HasAltPalette(player))
            Restored_NextColours(player);
        if (!single)
            PLAYER_COSTUME(player) ^= ALT_PALETTE;
        picked[side] = HasAltPalette(player);
        SHOWN_CHARACTER(side) = NOBODY;
        PlaySound(CURSOR_SOUND[side]);
    }
    circle_was_held[side] = held;

    if (ON_CHARACTER(side) != PLAYER_CHARACTER(player) && !look_came_in[side]) {
        if (Restored_LookOn(player))
            PLAYER_COSTUME(player) &= ~ALT_COSTUME;
        Restored_SetLook(player, 0);
    }
    held = PAD_HELD(pad) & PAD_L2;
    if (held && !l2_was_held[side] && PLAYER_JOIN(player) == CHOOSING &&
        ON_CHARACTER(side) == PLAYER_CHARACTER(player) && Restored_NextModel(player)) {
        SHOWN_CHARACTER(side) = NOBODY;
        RefreshScreenText();
        PlaySound(CURSOR_SOUND[side]);
    }
    l2_was_held[side] = held;
    look_came_in[side] = 0;
    Restored_SelectBlink(player);
    return SelectSideNormally(player);
}

static void KeepPicks(void)
{
    char *sides[2] = { PLAYER_1, PLAYER_2 };
    int i, other;

    for (i = 0; i < 2; i++) {
        if (picked[i] == NOBODY)
            continue;
        if (picked[i])
            PLAYER_COSTUME(sides[i]) |= ALT_PALETTE;
        else
            PLAYER_COSTUME(sides[i]) &= ~ALT_PALETTE;
    }

    Restored_WearLook(PLAYER_1);
    Restored_WearLook(PLAYER_2);

    if (PLAYER_CHARACTER(PLAYER_1) != PLAYER_CHARACTER(PLAYER_2) ||
        Restored_LookOn(PLAYER_1) != Restored_LookOn(PLAYER_2) ||
        PLAYER_COSTUME(PLAYER_1) != PLAYER_COSTUME(PLAYER_2))
        return;
    other = (picked[1] == NOBODY) ? 1 : (picked[0] == NOBODY) ? 0 : NOBODY;
    if (other != NOBODY)
        PLAYER_COSTUME(sides[other]) ^= ALT_PALETTE;
}

void Restored_FixMatchingCostumes(char *player)
{
    FixMatchingCostumes(player);
    KeepPicks();
}

void Restored_FixPickedCostume(char *player)
{
    int first = PLAYER_COSTUME(PLAYER_1) & ALT_PALETTE;
    int second = PLAYER_COSTUME(PLAYER_2) & ALT_PALETTE;

    FixMatchingCostumes(player);
    PLAYER_COSTUME(PLAYER_1) = (PLAYER_COSTUME(PLAYER_1) & ~ALT_PALETTE) | first;
    PLAYER_COSTUME(PLAYER_2) = (PLAYER_COSTUME(PLAYER_2) & ~ALT_PALETTE) | second;
}

void Restored_SelectCloses(void)
{
    char *sides[2] = { PLAYER_1, PLAYER_2 };
    int i;

    for (i = 0; i < 2; i++)
        if (picked[i] == NOBODY)
            PLAYER_COSTUME(sides[i]) &= ~ALT_PALETTE;
    KeepPicks();
    AfterSelect();
}

void Restored_SendPick(int id, int *message)
{
    char *player = message[PICK_SIDE] ? PLAYER_2 : PLAYER_1;

    if (HasAltPalette(player))
        message[PICK_FLAGS] |= PICK_PALETTE;
    else
        picked[message[PICK_SIDE] != 0] = NOBODY;
    message[PICK_FLAGS] |= Restored_LookOn(player) << PICK_LOOK_SHIFT;
    SendMessage(id, message);
}

void Restored_PickArrived(int *message)
{
    int side = message[PICK_SIDE];
    int look = (message[PICK_FLAGS] >> PICK_LOOK_SHIFT) & PICK_LOOK_MASK;
    char *player = side ? PLAYER_2 : PLAYER_1;

    if (side == 0 || side == 1)
        Restored_SetLook(player, look);
    PickArrived(message);
    if (side != 0 && side != 1)
        return;
    Restored_SetLook(player, look);
    look_came_in[side] = look;
    picked[side] = NOBODY;
    PLAYER_COSTUME(player) &= ~ALT_PALETTE;
    if (message[PICK_FLAGS] & PICK_PALETTE) {
        picked[side] = 1;
        PLAYER_COSTUME(player) |= ALT_PALETTE;
    }
    if (SELECT_SCREEN) {
        RefreshScreenText();
        if (look || picked[side] == 1)
            SHOWN_CHARACTER(side) = NOBODY;
    }
}
