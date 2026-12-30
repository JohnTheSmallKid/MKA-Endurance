#include "game.h"
#include "language.h"
#include "settings.h"
#include "online_menu.h"

#define MOD_SETTINGS            (*(volatile unsigned int *)0x006B6FB4)
#define SETTINGS_TAG            0x4D4B0000
#define SETTING_WIDESCREEN      0x0001
#define SETTING_XBOX_LAYOUT(n)  (0x0002 << (n))

#define WIDESCREEN_ON           (*(volatile int *)0x0064E09C)

#define ApplyAudioLevels        ((void (*)(void))0x001531D0)
#define ToggleWidescreen        ((void (*)(void))0x001532A0)
#define VideoDefaults           ((void (*)(void))0x001531F0)

static unsigned int Settings(void)
{
    unsigned int word = MOD_SETTINGS;
    return (word & 0xFFFF0000) == SETTINGS_TAG ? word & 0xFFFF : 0;
}

#ifdef INPUT_ONLINE
int Settings_Online(void)
{
    return Settings() >> 8 & 0x3F;
}

void Settings_KeepOnline(int bits)
{
    MOD_SETTINGS = SETTINGS_TAG | (Settings() & ~0x3F00) | (bits & 0x3F) << 8;
}
#endif

int Settings_Language(void)
{
    unsigned int word = Settings();
    int language = (word >> 3 & 1) | (word >> 14 & 3) << 1;
    return language < LANGUAGE_CHOICES ? language : ENGLISH;
}

void Settings_KeepLanguage(int language)
{
    MOD_SETTINGS = SETTINGS_TAG | (Settings() & ~0xC008) | (language & 1) << 3 | (language >> 1 & 3) << 14;
}

static void KeepSetting(unsigned int bit, int on)
{
    MOD_SETTINGS = SETTINGS_TAG | (on ? Settings() | bit : Settings() & ~bit);
}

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

#define CONFIG_PLAYER               (*(volatile int *)0x0064E080)
#define ScreenIntArgument           ((int (*)(void *command, int index))0x004C9820)
#define FindTexture                 ((void *(*)(int group, const char *name))0x00300B60)
#define OPTIONS_TEXTURES            0x8002A
#define PLATFORM_PS2                2
#define PLATFORM_XBOX               3
#define PS2_HIGHLIGHT_CHANNEL       3
#define XBOX_HIGHLIGHT_CHANNEL      5
#define ScreenChannel               ((void *(*)(int channels, int index))0x004CA480)
#define LAYOUT_TOGGLE               0x2F00

int Settings_XboxLayout(int port)
{
    return (port == 0 || port == 1) && (Settings() & SETTING_XBOX_LAYOUT(port));
}

#define SDAT_TAG            0x53444154
#define FARTHEST_SDAT       0x48000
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
        name = *(const char **)(word[5] + 4);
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

static const char *ps2_pictures[8] = {
    "PS2_BUTTONS_X", "PS2_BUTTONS_CIRC", "PS2_BUTTONS_SQR", "PS2_BUTTONS_TRI",
    "PS2_BUTTONS_L2", "PS2_BUTTONS_R2", "PS2_BUTTONS_R1", "PS2_BUTTONS_L1",
};
static const char *xbox_pictures[8] = {
    "XBOX_A_BTN", "XBOX_B_BTN", "XBOX_X_BTN", "XBOX_Y_BTN",
    "XBOX_WHITE_BTN", "XBOX_BLACK_BTN", "XBOX_R_TRIGGER", "XBOX_L_TRIGGER",
};
static void *swapped_picture, *swapped_back;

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

int Settings_PlatformCheck(void *command, int index)
{
    int platform = ScreenIntArgument(command, index);

#ifdef INPUT_ONLINE
    if (IS_ONLINE_MENU(platform))
        return OnlineMenu_Check(platform) ? PLATFORM_PS2 : 0;
#endif
    if (platform == LAYOUT_TOGGLE) {
        ToggleLayout();
        return 0;
    }
    if (platform != PLATFORM_PS2 && platform != PLATFORM_XBOX)
        return platform;
    if (!InControllerScreen(command))
        return platform;
    if (platform == PLATFORM_PS2)
        ShowXboxPictures(Settings_XboxLayout(CONFIG_PLAYER));
    if (Settings_XboxLayout(CONFIG_PLAYER)) {
        if (platform == PLATFORM_PS2)
            return PLATFORM_XBOX;
        if (platform == PLATFORM_XBOX)
            return PLATFORM_PS2;
    }
    return platform;
}

void *Settings_AnimChannel(void *command, char *screen)
{
    int channel = ScreenIntArgument(command, 0);

    if (channel == PS2_HIGHLIGHT_CHANNEL && SettingUpXboxPad(command))
        channel = XBOX_HIGHLIGHT_CHANNEL;
    return ScreenChannel(*(int *)(screen + 28), channel);
}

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

static int SetWith(const char *one, const char *other)
{
    int *file, *group, i, set;

    for (file = (int *)LOADED_FILES; file; file = (int *)file[6])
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

int Settings_Field(unsigned int mask, int shift)
{
    return (Settings() & mask) >> shift;
}

void Settings_SetField(unsigned int mask, int shift, int value)
{
    MOD_SETTINGS = SETTINGS_TAG | (Settings() & ~mask) | ((value << shift) & mask);
}
