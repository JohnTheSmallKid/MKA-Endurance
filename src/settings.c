/*
 * Settings the game forgets.
 *
 * Widescreen is in Options > Video, but the game keeps it in its own flag
 * (gp-24660) instead of the options block it saves with your profile
 * (0x006B6F60, 88 bytes), and boot always turns it off. So it never sticks.
 *
 * The last word of that block (0x006B6FB4) is never touched by the game, it
 * just gets saved and loaded with the rest. We keep our bits there, marked
 * with 'MK' in the top half so a retail save (0xFFFFFFFF there) reads as
 * nothing set. Retail Armageddon loads and saves the block as is, so a card
 * used with this mod still works in the real game and the other way round.
 *
 * The bits:  0x0001 widescreen
 *            0x0002 / 0x0004 Xbox button layout, controller 1 / 2
 *            0x0008 free
 *            0x0030 STAGES, 0x00C0 LADDER (ladder.c)
 */

#include "game.h"

#define MOD_SETTINGS            (*(volatile unsigned int *)0x006B6FB4)
#define SETTINGS_TAG            0x4D4B0000          /* 'MK' */
#define SETTING_WIDESCREEN      0x0001
#define SETTING_XBOX_LAYOUT(n)  (0x0002 << (n))         /* per controller port, n = 0 or 1 */

/* the options' widescreen flag (gp-24660), what Options > Video shows */
#define WIDESCREEN_ON           (*(volatile int *)0x0064E09C)

#define ApplyAudioLevels        ((void (*)(void))0x001531D0)   /* after a profile's options load */
#define ToggleWidescreen        ((void (*)(void))0x001532A0)   /* Options > Video > widescreen */
#define VideoDefaults           ((void (*)(void))0x001531F0)   /* restore defaults */

static unsigned int Settings(void)
{
    unsigned int word = MOD_SETTINGS;
    return (word & 0xFFFF0000) == SETTINGS_TAG ? word & 0xFFFF : 0;
}

static void KeepSetting(unsigned int bit, int on)
{
    MOD_SETTINGS = SETTINGS_TAG | (on ? Settings() | bit : Settings() & ~bit);
}

/* a profile's options just loaded (0x00295380), so put widescreen back the
 * way it was saved */
void Settings_Loaded(void)
{
    ApplyAudioLevels();
    if (!(Settings() & SETTING_WIDESCREEN) != !WIDESCREEN_ON)
        ToggleWidescreen();
}

void Settings_ToggleWidescreen(void)
{
    ToggleWidescreen();
    KeepSetting(SETTING_WIDESCREEN, WIDESCREEN_ON);
}

void Settings_VideoDefaults(void)
{
    VideoDefaults();
    KeepSetting(SETTING_WIDESCREEN, 0);
}

/* ---- Xbox controller layout --------------------------------------------- */
/*
 * The controller screen (op_controllerconfig) still has the Xbox version's
 * view in it: the pad, a highlight per Xbox button (the patched
 * screen has the pad picture back and the highlights sorted). The screen hides it with a
 * platform check (screen command 0xEA60: 2 = PS2, 3 = Xbox). For a player who
 * picked the Xbox layout that check answers Xbox, the 8 button pictures show
 * the Xbox ones by position on the pad, and the highlight moves on the Xbox
 * pad's animation channel (5) instead of the PS2 pad's (3).
 *
 * Left/Right on the screen's title row asks the platform check about
 * LAYOUT_TOGGLE (added to the screen), and that flips it
 * for whoever is setting up.
 */
#define CONFIG_PLAYER               (*(volatile int *)0x0064E080)   /* gp-24688, whose buttons */
#define ScreenIntArgument           ((int (*)(void *command, int index))0x004C9820)
#define FindTexture                 ((void *(*)(int group, const char *name))0x00300B60)
#define OPTIONS_TEXTURES            0x8002A
#define PLATFORM_PS2                2
#define PLATFORM_XBOX               3
#define PS2_HIGHLIGHT_CHANNEL       3
#define XBOX_HIGHLIGHT_CHANNEL      5
#define ScreenChannel               ((void *(*)(int channels, int index))0x004CA480)
#define LAYOUT_TOGGLE               0x2F00          /* our own "platform", flips the layout */

int Settings_XboxLayout(int port)
{
    return (port == 0 || port == 1) && (Settings() & SETTING_XBOX_LAYOUT(port));
}

/*
 * Is this script command one of the controller screen's? Every screen uses
 * the same commands, so it's told by where the command sits: a loaded
 * screen starts with its SDAT block ("TADS"), whose word at 0x14 points at
 * its string table, and string 0 is the screen's name. The command is in
 * the block, so walk back to the first SDAT and look at the name.
 */
#define SDAT_TAG            0x53444154                  /* "TADS" */
#define FARTHEST_SDAT       0x48000                     /* bigger than any screen */
static const char controller_screen[] = "op_controllerconfig";

static int InControllerScreen(void *command)
{
    unsigned int *word = (unsigned int *)((unsigned int)command & ~3u);
    unsigned int *stop = word - FARTHEST_SDAT / 4;
    const char *name;
    int i;

    for (; word > stop; word--) {
        if (*word != SDAT_TAG)
            continue;
        name = *(const char **)(word[5] + 4);           /* table: count, then the strings */
        for (i = 0; controller_screen[i] && name[i] == controller_screen[i]; i++)
            ;
        return !controller_screen[i] && !name[i];
    }
    return 0;
}

static int SettingUpXboxPad(void *command)
{
    return Settings_XboxLayout(CONFIG_PLAYER) && InControllerScreen(command);
}

/*
 * The button pictures. Each name in the options textures is an entry whose
 * first word points at the picture, and the rows keep the PS2 entries. So
 * for an Xbox pad the 8 PS2 entries and their Xbox ones (by position on the
 * pad, L1/R1 on the triggers) trade pictures, and every row shows the Xbox
 * button at once. swapped_picture remembers what PS2_BUTTONS_X held after a
 * trade, so a reloaded (untraded) set isn't traded back the wrong way.
 */
static const char *ps2_pictures[8] = {
    "PS2_BUTTONS_X", "PS2_BUTTONS_CIRC", "PS2_BUTTONS_SQR", "PS2_BUTTONS_TRI",
    "PS2_BUTTONS_L2", "PS2_BUTTONS_R2", "PS2_BUTTONS_R1", "PS2_BUTTONS_L1",
};
static const char *xbox_pictures[8] = {
    "XBOX_A_BTN", "XBOX_B_BTN", "XBOX_X_BTN", "XBOX_Y_BTN",
    "XBOX_WHITE_BTN", "XBOX_BLACK_BTN", "XBOX_R_TRIGGER", "XBOX_L_TRIGGER",
};
static void *swapped_picture, *swapped_back;

/* the PS2 pictures show the Xbox ones (xbox) or their own. *mark is what the
   first PS2 entry held after the last trade */
static void TradePictures(int textures, const char **ps2_names, const char **xbox_names, int count,
                          int xbox, void **mark)
{
    void **ps2[8], **other[8];
    void *keep;
    int i;

    for (i = 0; i < count; i++) {
        ps2[i] = FindTexture(textures, ps2_names[i]);
        other[i] = FindTexture(textures, xbox_names[i]);
        if (!ps2[i] || !other[i])
            return;
    }
    if ((*mark && *ps2[0] == *mark) == !!xbox)
        return;
    for (i = 0; i < count; i++) {
        keep = *ps2[i];
        *ps2[i] = *other[i];
        *other[i] = keep;
    }
    *mark = xbox ? *ps2[0] : 0;
}

static void ShowXboxPictures(int xbox)
{
    TradePictures(OPTIONS_TEXTURES, ps2_pictures, xbox_pictures, 8, xbox, &swapped_picture);
}

static void ToggleLayout(void)
{
    int port = CONFIG_PLAYER;

    if (port == 0 || port == 1)
        KeepSetting(SETTING_XBOX_LAYOUT(port), !Settings_XboxLayout(port));
    ShowXboxPictures(Settings_XboxLayout(port));
}

/* the screen's "if platform is" check (0xEA60), at its argument read */
int Settings_PlatformCheck(void *command, int index)
{
    int platform = ScreenIntArgument(command, index);

    if (platform == LAYOUT_TOGGLE) {
        ToggleLayout();
        return 0;
    }
    if (platform != PLATFORM_PS2 && platform != PLATFORM_XBOX)
        return platform;
    if (!InControllerScreen(command))
        return platform;
    if (platform == PLATFORM_PS2)
        ShowXboxPictures(Settings_XboxLayout(CONFIG_PLAYER));   /* the screen opening */
    if (Settings_XboxLayout(CONFIG_PLAYER)) {
        if (platform == PLATFORM_PS2)
            return PLATFORM_XBOX;
        if (platform == PLATFORM_XBOX)
            return PLATFORM_PS2;
    }
    return platform;
}

/* the "set channel time" command's channel lookup (it reads argument 0 and
   asks the screen for that channel) */
void *Settings_AnimChannel(void *command, char *screen)
{
    int channel = ScreenIntArgument(command, 0);

    if (channel == PS2_HIGHLIGHT_CHANNEL && SettingUpXboxPad(command))
        channel = XBOX_HIGHLIGHT_CHANNEL;
    return ScreenChannel(*(int *)(screen + 28), channel);
}

/*
 * The move list. It writes buttons as the letters "LRlrABXY" (one per PS2
 * button bit) going by a button mapping, and MOVELIST_FONT draws them as PS2
 * buttons. The list's own record (0x00794D74, checked against its serial
 * at 0x00794D78) points at the player it's for (+8), whose first word is
 * their controller port (0x0066012C is player 1's). For a player on the Xbox
 * layout the letters become ones that have Xbox buttons drawn
 * for them, so each player's list shows their own pad.
 */
#define ButtonLetters   ((void (*)(const char *letters, char *text, int swap, char *mapping))0x0016EA00)
#define MOVE_LIST        (*(char **)0x00794D74)
#define MOVE_LIST_SERIAL (*(volatile int *)0x00794D78)
#define PLAYER1_PORT     (*(volatile int *)0x0066012C)

static int MoveListPort(void)
{
    char *list = MOVE_LIST;

    if (list && *(int *)(list + 4) == MOVE_LIST_SERIAL && *(int **)(list + 8))
        return **(int **)(list + 8);
    return PLAYER1_PORT;
}
/*
 * Texture sets are asked for as (file << 16) | group, and the loaded files
 * are a list at 0x0069F10C: id at 0, how many groups at 8, the groups at 20
 * (6 words each, group number first), next file at 24. The set with both
 * BACK pictures is the pause screen's (only those groups got the Y).
 */
#define LOADED_FILES     (*(int **)0x0069F10C)

static int SetWith(const char *one, const char *other)
{
    int *file, *group, i, set;

    for (file = LOADED_FILES; file; file = (int *)file[6])
        for (i = 0, group = (int *)file[5]; i < file[2]; i++, group += 6) {
            set = (file[0] << 16) | (group[0] & 0xFFFF);
            if (FindTexture(set, one) && FindTexture(set, other))
                return set;
        }
    return -1;
}

void Settings_ButtonLetters(const char *letters, char *text, int swap, char *mapping)
{
    static const char ps2[] = "LRlrABXY", xbox[] = "kmijabxy";
    static const char *ps2_back[] = { "PS2_TRIANGLE_BTN" }, *xbox_back[] = { "XBOX_Y_BTN" };
    int on_xbox = Settings_XboxLayout(MoveListPort()), pause, i;

    ButtonLetters(letters, text, swap, mapping);
    /* and the BACK prompt under the list (the Y picture is added to its set) */
    pause = SetWith(ps2_back[0], xbox_back[0]);
    if (pause != -1)
        TradePictures(pause, ps2_back, xbox_back, 1, on_xbox, &swapped_back);
    if (!on_xbox)
        return;
    for (; *text; text++)
        for (i = 0; ps2[i]; i++)
            if (*text == ps2[i]) {
                *text = xbox[i];
                break;
            }
}


/* ---- the Gameplay screen's extra rows (ladder.c) ------------------------ */

int Settings_Field(unsigned int mask, int shift)
{
    return (Settings() & mask) >> shift;
}

void Settings_SetField(unsigned int mask, int shift, int value)
{
    MOD_SETTINGS = SETTINGS_TAG | (Settings() & ~mask) | ((value << shift) & mask);
}
