/*
 * Palette select on character select.
 *
 * Circle swaps the fighter you're on to their other palette, the one the game
 * only ever used for mirror matches. Circle again swaps back. Holding Start
 * when you pick still gets their alternate costume, so Circle then Start gets
 * the alternate costume in the other palette. In practice you pick the dummy
 * with your own controller too, so it works on that side as well.
 *
 * The palette is bit 0x02 of the player's costume byte (Player +0x14, bit
 * 0x01 is the alternate costume). With it set the fighter loads the second
 * look in their file, the _ap.sec group. Fighters without a real second
 * palette just look the same.
 *
 * Each side has a preview process on the select screen (0x0018CD80, put back
 * on the schedule every frame by 0x0018D0C0 / 0x0018D0D0). It rebuilds the
 * preview from the costume byte whenever the fighter it shows (select screen
 * +32 / +76) isn't the one you're on. So Circle flips the bit and wipes that,
 * and the preview redoes itself in the new palette next frame.
 *
 * Before a fight 0x0018A380 sorts out mirror matches and wipes the palette
 * bit unless both sides are the same fighter in the same costume. It's
 * wrapped so your pick stays. Only when both sides would look exactly alike
 * does the side that didn't pick (usually the CPU) get the other palette.
 */

#include "restored.h"

#define SelectSideNormally      ((int (*)(char *player))0x0018CD80)
#define FixMatchingCostumes     ((void (*)(char *player))0x0018A380)
#define PlaySound               ((void (*)(int id))0x0012BF10)
#define GetGameMode             ((int (*)(void))0x00185CB0)
#define PRACTICE                4

#define PLAYER_1                ((char *)0x0066012C)
#define PLAYER_2                ((char *)0x00660174)
#define PLAYER_PAD(p)           (*(volatile int *)((p) + 0x00))
#define PLAYER_JOIN(p)          (*(volatile int *)((p) + 0x08))
#define PLAYER_COSTUME(p)       (*(volatile unsigned char *)((p) + 0x14))
#define PLAYER_CHARACTER(p)     (*(volatile int *)((p) + 0x2C))
#define CHOOSING                1           /* join state while you're still picking */

#define PAD_HELD(pad)           (*(volatile unsigned int *)(0x0066025C + 0x20 * (pad)))
#define PAD_CIRCLE              0x20

#define ALT_PALETTE             0x02
#define RANDOM                  63
#define NOBODY                  (-1)

/* the select screen, and its fields for player 1 / player 2 */
#define SELECT_SCREEN           (*(char *volatile *)0x00794D74)
#define ON_CHARACTER(side)      (*(volatile int *)(SELECT_SCREEN + ((side) ? 72 : 28)))
#define SHOWN_CHARACTER(side)   (*(volatile int *)(SELECT_SCREEN + ((side) ? 76 : 32)))

static const int CURSOR_SOUND[2] = { 75035, 75036 };

static unsigned int circle_was_held[2];
static int picked[2] = { NOBODY, NOBODY };      /* the palette each side picked, if they did */

static int HasAltPalette(char *player)
{
    return (PLAYER_COSTUME(player) & ALT_PALETTE) != 0;
}

/* in practice your controller picks the dummy too (same as the game's pick handler, 0x0018A620) */
static int PadPicking(char *player)
{
    return PLAYER_PAD(GetGameMode() == PRACTICE ? PLAYER_1 : player);
}

/* every frame for each side while character select is up */
int Restored_SelectSide(char *player)
{
    int side = (player == PLAYER_2);
    int pad = PadPicking(player);
    unsigned int held;

    /* nothing else touches the palette bit here, so if it doesn't match the
     * pick anymore the game started a new select screen and cleared it */
    if (picked[side] != NOBODY && HasAltPalette(player) != picked[side])
        picked[side] = NOBODY;
    if (pad < 0 || pad > 1 || !SELECT_SCREEN)
        return SelectSideNormally(player);

    held = PAD_HELD(pad) & PAD_CIRCLE;
    if (held && !circle_was_held[side] && PLAYER_JOIN(player) == CHOOSING &&
        ON_CHARACTER(side) != RANDOM && ON_CHARACTER(side) == PLAYER_CHARACTER(player)) {
        PLAYER_COSTUME(player) ^= ALT_PALETTE;
        picked[side] = HasAltPalette(player);
        SHOWN_CHARACTER(side) = NOBODY;
        PlaySound(CURSOR_SOUND[side]);
    }
    circle_was_held[side] = held;
    return SelectSideNormally(player);
}

/* the game's mirror match fix before a fight (0x001364C4, 0x00334F44, and Endurance) */
void Restored_FixMatchingCostumes(char *player)
{
    char *sides[2] = { PLAYER_1, PLAYER_2 };
    int i, other;

    FixMatchingCostumes(player);
    for (i = 0; i < 2; i++) {
        if (picked[i] == NOBODY)
            continue;
        if (picked[i])
            PLAYER_COSTUME(sides[i]) |= ALT_PALETTE;
        else
            PLAYER_COSTUME(sides[i]) &= ~ALT_PALETTE;
    }

    if (PLAYER_CHARACTER(PLAYER_1) != PLAYER_CHARACTER(PLAYER_2) ||
        PLAYER_COSTUME(PLAYER_1) != PLAYER_COSTUME(PLAYER_2))
        return;
    /* both would look the same, the side that didn't pick gets the other palette */
    other = (picked[1] == NOBODY) ? 1 : (picked[0] == NOBODY) ? 0 : NOBODY;
    if (other != NOBODY)
        PLAYER_COSTUME(sides[other]) ^= ALT_PALETTE;
}
