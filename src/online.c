#ifdef OWN_SERVER

#include "game.h"

#define NAME_SERVER_LENGTH  16

const char Online_NameServers[2][NAME_SERVER_LENGTH] = {
    "147.135.113.129",
    "",
};

#define DRAWING_OFF_FLAG        0x01
#define SCREEN_CHARACTER_SELECT 4
#define CurrentScreen           ((int (*)(void))0x00185DF0)
#define MEETING_POINT           (*(volatile signed char *)0x0064EE04)
#define MEETING_POINT_DONE      (*(volatile int *)0x0064EE00)

#define LONGEST_LOAD            (180 * 60)

#define REGULAR_FIGHT           ((unsigned)*(volatile int *)0x0064DEA4 < 2)
#define MEETING_WAIT            (*(volatile int *)0x0064CCD8)
#define LOAD_WAIT_FRAMES        (90 * 60)
#define GAMES_OWN_WAIT_FRAMES   (5 * 60)

void Online_SetWait(void)
{
    MEETING_WAIT = REGULAR_FIGHT ? LOAD_WAIT_FRAMES : GAMES_OWN_WAIT_FRAMES;
}

int Online_SkipSilenceCheck(void)
{
    static int frames;
    int loading = REGULAR_FIGHT && ((GAME_FLAGS_0 & DRAWING_OFF_FLAG)
        || (CurrentScreen() == SCREEN_CHARACTER_SELECT && MEETING_POINT != MEETING_POINT_DONE));

    if (!loading) {
        frames = 0;
        return 0;
    }
    if (frames >= LONGEST_LOAD)
        return 0;
    frames++;
    return 1;
}

typedef struct {
    int unknown[4];
    int offset;
} FighterTransfer;

#define FIGHTER_TRANSFER    (*(FighterTransfer *volatile *)0x0064DF4C)
#define SendToOpponent      ((int (*)(int, void *))0x00341BE0)

int Online_SendFighterPiece(int message, unsigned short *piece)
{
    int sent = SendToOpponent(message, piece);

    if (sent != 1)
        FIGHTER_TRANSFER->offset -= piece[0];
    return sent;
}

#define MENU_LISTENS_TO     (*(volatile int *)0x0064EB6C)

int Online_MenuPlayer(void)
{
    return !(GAME_FLAGS_4 & 2) && MENU_LISTENS_TO == 2 ? 2 : 1;
}

#endif
