/*
 * The Wii's 3 extra main menu scenes, on PS2.
 *
 * The main menu (MainMenu_HandleChoice, 0x00155250) picks a random scene the
 * first time and then goes through them in order, from a table of screen
 * paths at 0x005A1180 (shang, kano, mileena, scorpion, cage). The Wii has 3
 * more: Cyrax and Sektor, Raiden and Shinnok, Shao Kahn and Sindel. The SLUS
 * patch points the menu at the table of 8 here instead and makes it count to 8.
 *
 * Scenes get loaded by path. Each folder is one screen_engine.ssf group
 * called "scr_<folder>.sec" (0x002F1A10), looked up by name in the file's
 * TOC at 0x0061D630. The Wii scenes are new groups at the end of the
 * file, but the TOC has no room for them, so they get their own TOC here:
 * the 2 groups every menu scene needs (the game's own keys) and then the 3
 * new ones. The patcher fills in where they are.
 */

#include "game.h"
#include "endurance.h"

typedef struct MenuKey {            /* (name, TOC, kind: 1 = art, 0) */
    const char *name;
    const void *table;
    int kind;
    int unused;
} MenuKey;

typedef struct MenuEntry {
    const MenuKey *key;
    int offset, size;
} MenuEntry;

typedef struct MenuTable {
    const void *file_key;
    int unused[2];
    MenuEntry entries[5];
    int end[3];
} MenuTable;

#define SCREEN_FILE_KEY         ((const void *)0x005B94B8)     /* screen_engine.ssf */
#define SCREEN_TABLE            ((void *)0x0061D630)
#define KEY_COMMON              ((const MenuKey *)0x005B7898)  /* "scr_common.sec" (TOC entry 5) */
#define KEY_MAIN_MENU           ((const MenuKey *)0x005B7C08)  /* "scr_main_menu.sec" (TOC entry 60) */
#define SelectArchive           ((void (*)(void *table))0x0026F070)
#define LoadGroupByName         ((int (*)(int pool, const char *name, int flag))0x0019B7C0)
#define FinishLoading           ((void (*)(int pool))0x0019B3E0)
#define LoadScreenNormally      ((void (*)(const char *path, int pool))0x002F1A10)

extern const MenuTable Endurance_MenuToc;

static const char CYRAX_GROUP[] = "scr_cyrax.sec";
static const char RAIDEN_GROUP[] = "scr_raiden.sec";
static const char SHAO_GROUP[] = "scr_shao.sec";

static const MenuKey cyrax_key = { CYRAX_GROUP, &Endurance_MenuToc, 1, 0 };
static const MenuKey raiden_key = { RAIDEN_GROUP, &Endurance_MenuToc, 1, 0 };
static const MenuKey shao_key = { SHAO_GROUP, &Endurance_MenuToc, 1, 0 };

/* offsets and sizes get filled in by the patcher (screen_engine.ssf groups
 * 5, 60, then the 3 new ones, in that order) */
const MenuTable Endurance_MenuToc __attribute__((used, aligned(16))) = {
    SCREEN_FILE_KEY, { 0, 0 },
    {
        { KEY_COMMON, 0, 0 },
        { KEY_MAIN_MENU, 0, 0 },
        { &cyrax_key, 0, 0 },
        { &raiden_key, 0, 0 },
        { &shao_key, 0, 0 },
    },
    { 0, 0, 0 }
};

/* PS2's 5 scenes first (pointing at the game's own path strings), then the Wii's 3 */
#define FIRST_WII_SCENE         5

const char *const Endurance_MenuScenes[8] __attribute__((used, aligned(16))) = {
    (const char *)0x005F8D90,       /* common/main_menu/shang/m_mode_select_shang */
    (const char *)0x005F8DC0,       /* .../kano/... */
    (const char *)0x005F8DF0,       /* .../mileena/... */
    (const char *)0x005F8E20,       /* .../scorpion/... */
    (const char *)0x005F8E60,       /* .../cage/... */
    "common/main_menu/cyrax/m_mode_select_cyrax",
    "common/main_menu/raiden/m_mode_select_raiden",
    "common/main_menu/shao/m_mode_select_shao",
};

static const char *const WII_SCENE_GROUPS[3] = { CYRAX_GROUP, RAIDEN_GROUP, SHAO_GROUP };

/*
 * Replaces the menu's scene load (0x00155480, 0x002F1A10). Wii scenes load
 * the same way the game does it (common, main_menu, then the scene's group)
 * but out of the TOC here. The game's own scenes load like normal.
 */

void Endurance_LoadMenuScreen(const char *path, int pool)
{
    int i;

    /* back at the main menu so Konquest gets its fonts back (Endurance
     * borrows 2 of its entries during fights, see endurance_banners.c) */
    Endurance_ReturnFonts();

    for (i = FIRST_WII_SCENE; i < 8; i++)
        if (path == Endurance_MenuScenes[i])
            break;
    if (i == 8) {
        LoadScreenNormally(path, pool);
        return;
    }
    Trace_Start();
    Trace(TRACE_MENU_START);
    SelectArchive((void *)&Endurance_MenuToc);
    Trace(TRACE_MENU_SELECTED);
    LoadGroupByName(pool, KEY_COMMON->name, 0);
    Trace(TRACE_MENU_COMMON);
    LoadGroupByName(pool, KEY_MAIN_MENU->name, 0);
    Trace(TRACE_MENU_MAIN_MENU);
    LoadGroupByName(pool, WII_SCENE_GROUPS[i - FIRST_WII_SCENE], 0);
    Trace(TRACE_MENU_SCENE);
    FinishLoading(pool);
    Trace(TRACE_MENU_FINISHED);
    SelectArchive(SCREEN_TABLE);
    Trace(TRACE_MENU_DONE);
}

/*
 * When the screen gets built, each folder in the path looks its group up
 * by name again (0x002F7F80, "scr_<folder>.sec" in the game's TOC through
 * 0x0026EC40, hooked here). The Wii scenes aren't in that TOC so their
 * keys get handed back here instead. They're already loaded from above and the
 * loader tracks them by key, so they don't load twice.
 */
#define FindGroupByName         ((const MenuKey *(*)(const char *name))0x0026EC40)

static int SameName(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

const void *Restored_FindScreenGroup(const char *name);

const MenuKey *Endurance_FindScreenGroup(const char *name)
{
    static const MenuKey *const wii_keys[3] = { &cyrax_key, &raiden_key, &shao_key };
    const MenuKey *key = FindGroupByName(name);
    int i;

    if (key)
        return key;
    for (i = 0; i < 3; i++)
        if (SameName(name, wii_keys[i]->name))
            return wii_keys[i];
    /* not one of these, maybe the Nexus loading scene (screens.c) */
    return (const MenuKey *)Restored_FindScreenGroup(name);
}
