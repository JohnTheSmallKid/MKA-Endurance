#ifdef INPUT_ONLINE

#include "game.h"
#include "online_menu.h"

#define FindScreenString    ((const char *(*)(void *table, const char *key))0x00240370)

enum { ROW_DELAY, ROW_ROLLBACK, ROW_NUMBERS, ROW_BACK, ROWS };
#define ROW_SETTINGS        2

#define LONGEST_CHOICE      8

static const char *const usual_text[ROWS] = { "Resume", "MoveList", 0, "QUIT_GAME_title" };

static int open;
static char texts[ROWS][2][32];
static unsigned char shown[ROWS];

int InputOnline_IsShared(void);
int Settings_Online(void);
void Settings_KeepOnline(int bits);

int OnlineMenu_Delay(void)          { return Settings_Online() & 0xF; }
int OnlineMenu_RollbackOff(void)    { return Settings_Online() & 0x10; }
int OnlineMenu_NumbersOff(void)     { return !(Settings_Online() & 0x20); }

static void Change(int row, int by)
{
    int bits = Settings_Online(), delay = bits & 0xF;

    if (row == ROW_DELAY) {
        delay += by;
        if (delay > LONGEST_CHOICE)
            delay = 0;
        if (delay < 0)
            delay = LONGEST_CHOICE;
        bits = (bits & ~0xF) | delay;
    } else if (row == ROW_ROLLBACK) {
        bits ^= 0x10;
    } else if (row == ROW_NUMBERS) {
        bits ^= 0x20;
    }
    Settings_KeepOnline(bits);
}

int OnlineMenu_Check(int number)
{
    int row = number & 0xF;

    if (!InputOnline_IsShared())
        return 0;
    if (number == ONLINE_MENU_OPENED) {
        open = 0;
        return 1;
    }
    if (row >= ROWS)
        return 0;
    if ((number & ~0xF) == ONLINE_MENU_PICKED) {
        if (!open) {
            open = row == ROW_SETTINGS;
            return open;
        }
        if (row == ROW_BACK)
            open = 0;
        else
            Change(row, 1);
        return 1;
    }
    if (!open || row == ROW_BACK)
        return 0;
    Change(row, (number & ~0xF) == ONLINE_MENU_LEFT ? -1 : 1);
    return 1;
}

static const char *RowText(void *table, int row)
{
    char *text;

    if (!open && usual_text[row])
        return FindScreenString(table, usual_text[row]);
    shown[row] ^= 1;
    text = texts[row][shown[row]];
    if (!open)
        FormatText(text, "ONLINE SETTINGS");
    else if (row == ROW_BACK)
        FormatText(text, "BACK");
    else if (row == ROW_ROLLBACK)
        FormatText(text, OnlineMenu_RollbackOff() ? "ROLLBACK: OFF" : "ROLLBACK: ON");
    else if (row == ROW_NUMBERS)
        FormatText(text, OnlineMenu_NumbersOff() ? "SHOW NUMBERS: OFF" : "SHOW NUMBERS: ON");
    else if (OnlineMenu_Delay())
        FormatText(text, "INPUT DELAY: %d", OnlineMenu_Delay());
    else
        FormatText(text, "INPUT DELAY: AUTO");
    return text;
}

const char *OnlineMenu_Text(void *table, const char *key)
{
    static const char ours[] = "online_row_";
    int i;

    for (i = 0; key && ours[i] && key[i] == ours[i]; i++)
        ;
    if (key && !ours[i] && key[i] >= '0' && key[i] < '0' + ROWS)
        return RowText(table, key[i] - '0');
    return FindScreenString(table, key);
}

#endif
