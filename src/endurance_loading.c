/*
 * Endurance loading screen.
 *
 * Same as the Wii's Endurance case in its loading screen setup (mk7.dol
 * 0x801935E0). Your side shows your character's screen like normal, the
 * CPU's side shows "load_endurance.sec" (Blaze's screen but it says
 * ENDURANCE instead of ARMAGEDDON). If the opponent actually is Blaze it
 * just uses his normal screen.
 *
 * The PS2 setup (0x001688F0) has no case for mode 0x12 so the loading
 * screen was just empty. load_screen_endurance_check in hooks.S calls
 * Endurance_SetLoadScreens() for it now.
 *
 * Loading screens are groups in pselart.ssf. The loader (0x00168C60) finds
 * them by name in its TOC at 0x0060FBA0, which has no room for one more, so
 * the loader gets pointed at a copy, Endurance_LoadScreenToc. The patcher
 * copies the game's 90 groups into it and fills in where load_endurance.sec
 * and load_khameleon.sec are (the two groups added to the end of pselart.ssf,
 * in that order).
 */

#include "game.h"
#include "endurance.h"

/* character table, 20 bytes each (the moved copy, see KHAMELEON in game.h) */
typedef struct CharacterEntry {
    const char *name;
    const void *files[2];
    const char *script;
    const char *load_screen;
} CharacterEntry;
#define CHARACTER_TABLE         ((const CharacterEntry *)Restored_Characters)

/* Kreate-A-Fighters get 1 of 6 random screens from 1 of 2 sets
 * (0x001689E0, 0x004EF180(side) picks the set) */
#define CreatedFighterSet       ((int (*)(int side))0x004EF180)
#define CREATED_FIGHTER_SCREENS_0 ((const char *const *)0x005A1930)
#define CREATED_FIGHTER_SCREENS_1 ((const char *const *)0x005A1950)
#define CREATED_FIGHTER_SCREEN_COUNT 6

/* stage loading art, same way every mode sets it (0x00168ACC) */
#define CURRENT_STAGE           (*(volatile int *)0x00660094)
#define STAGE_COUNT             0x38
#define STAGE_LOAD_ART(stage)   (*(const void *const *)(0x005A0A08 + 24 * (stage)))

/* The picked stage sits in FORCED_STAGE and only becomes CURRENT_STAGE at
 * fight start (0x00168520), after the loading screen. CURRENT_STAGE here is
 * still the last match's, so use the queued one if there is one. */
static int UpcomingStage(void)
{
    int stage = FORCED_STAGE;
    return (stage >= 0 && stage < STAGE_COUNT) ? stage : CURRENT_STAGE;
}

/* the loader's object (0x00168C60's data): +0x10 stage art, +0x14 P1's
 * screen, +0x18 P2's */
#define LOADER_STAGE_ART(l)     (*(const void **)((l) + 0x10))
#define LOADER_SCREEN(l, side)  (*(const char **)((l) + 0x14 + 4 * (side)))

/* ---- copy of pselart.ssf's TOC, with load_endurance.sec added ---------- */

#define LOAD_SCREEN_GAME_GROUPS 90

typedef struct ArchiveKey {
    const char *name;
    const void *table;
    int kind;
    int unused;
} ArchiveKey;

typedef struct TocEntry {
    const void *key;
    int offset, size;
} TocEntry;

/* two more after the game's: Endurance's and Khameleon's (screens.c) */
typedef struct LoadScreenToc {
    const void *file_key;
    int unused[2];
    TocEntry groups[LOAD_SCREEN_GAME_GROUPS + 2];
    int end[3];
} LoadScreenToc;

static const char LOAD_ENDURANCE[] = "load_endurance.sec";
extern const char Restored_KhameleonLoading[];

extern const LoadScreenToc Endurance_LoadScreenToc;
static const ArchiveKey load_endurance_key = { LOAD_ENDURANCE, &Endurance_LoadScreenToc, 1, 0 };
static const ArchiveKey load_khameleon_key = { Restored_KhameleonLoading, &Endurance_LoadScreenToc, 1, 0 };
const LoadScreenToc Endurance_LoadScreenToc __attribute__((used, aligned(16))) = {
    0, { 0, 0 },
    {
        [LOAD_SCREEN_GAME_GROUPS] = { &load_endurance_key, 0, 0 },
        [LOAD_SCREEN_GAME_GROUPS + 1] = { &load_khameleon_key, 0, 0 },
    },
    { 0, 0, 0 }
};

/* ---- the title, ENDURANCE instead of ARMAGEDDON ------------------------- */

/*
 * The Wii's loading scenes say "endurance" (font OptimusPrSemiBold) where
 * the PS2 says ARMAGEDDON. That's two 256x64 textures, MKA_LEFT and
 * MKA_RIGHT, in every stage's scene group (scr_<stage>.sec, loaded into
 * pool 0x50011 by 0x002F1A10).
 *
 * Drawing over them doesn't work, the scene clears anything on top when it
 * starts. So the loaded textures themselves get changed instead.
 * END_LOAD_TITLE is in the Endurance art: the Wii font's glyph pixels 1:1,
 * packed into a texture laid out exactly like MKA_LEFT. That gets unpacked
 * into MKA_LEFT and MKA_RIGHT, pixels and palette. Both get new texture ids
 * so the GS doesn't reuse its cached ARMAGEDDON (it caches by id), and so if
 * a later load puts ARMAGEDDON back it gets caught and redone.
 *
 * A loaded group (found the same way 0x00300B60 does it): +0x14 entry count,
 * +0x18 next, +0x20 entries 16 bytes each (type, data, size, name). A loaded
 * texture's data is the same as the file bytes except word 0 (its object)
 * and the transfer tags at 0x100..0x18F (checked over PINE). Pixels and
 * palette are the same as the file.
 */
#define LOADER_POOLS            (*(char **)0x0069F10C)
#define LOADING_POOL            0x00050011
#define ANY_POOL                0
#define TEXTURE_ENTRY           2
#define TITLE_WIDTH             256
#define TITLE_HEIGHT            64
#define TITLE_PIXEL_OFFSET      0x250       /* has to match the art */
#define TITLE_PALETTE_OFFSET    0x42D0
#define TITLE_PALETTE_SIZE      0x400
#define TEXTURE_ID_A            0x2E        /* two big endian 16 bit ids */
#define TEXTURE_ID_B            0x3E
#define LOAD_TITLE_PROCESS      0x7E02      /* game never uses this id */
#define LOAD_TITLE_PRIORITY     32

static int SameName(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* finds a loaded entry's data by type and name, in one pool or any */
static unsigned char *FindLoaded(int pool, int type, const char *name)
{
    char *p, *group;
    int i, k;

    for (p = LOADER_POOLS; p; p = *(char **)(p + 24)) {
        if (pool && *(int *)p != (pool >> 16))
            continue;
        for (i = 0; i < *(int *)(p + 8); i++) {
            char *sub = *(char **)(p + 20) + 24 * i;
            if (pool && *(int *)sub != (pool & 0xFFFF))
                continue;
            for (group = *(char **)(sub + 16); group; group = *(char **)(group + 0x18)) {
                char *entries = *(char **)(group + 0x20);
                for (k = 0; entries && k < *(int *)(group + 0x14); k++) {
                    char *entry = entries + 16 * k;
                    if (*(int *)entry == type && SameName(*(const char **)(entry + 12), name))
                        return *(unsigned char **)(entry + 4);
                }
            }
        }
    }
    return 0;
}

static unsigned char *FindLoadedTexture(int pool, const char *name)
{
    return FindLoaded(pool, TEXTURE_ENTRY, name);
}

/* Where texel (x, y) of a 256x64 8 bit texture sits in its data. It's the
 * GS PSMT8 layout read back as the PSMCT32 rect (128x32) it gets uploaded
 * as. Checked against every texel. */
static const unsigned char BLOCK_8[4][8] = {
    { 0, 1, 4, 5, 16, 17, 20, 21 }, { 2, 3, 6, 7, 18, 19, 22, 23 },
    { 8, 9, 12, 13, 24, 25, 28, 29 }, { 10, 11, 14, 15, 26, 27, 30, 31 },
};
static const unsigned char COLUMN_8[16][16] = {
    { 0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54 },
    { 8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62 },
    { 33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23 },
    { 41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31 },
    { 96, 100, 112, 116, 64, 68, 80, 84, 98, 102, 114, 118, 66, 70, 82, 86 },
    { 104, 108, 120, 124, 72, 76, 88, 92, 106, 110, 122, 126, 74, 78, 90, 94 },
    { 65, 69, 81, 85, 97, 101, 113, 117, 67, 71, 83, 87, 99, 103, 115, 119 },
    { 73, 77, 89, 93, 105, 109, 121, 125, 75, 79, 91, 95, 107, 111, 123, 127 },
    { 128, 132, 144, 148, 160, 164, 176, 180, 130, 134, 146, 150, 162, 166, 178, 182 },
    { 136, 140, 152, 156, 168, 172, 184, 188, 138, 142, 154, 158, 170, 174, 186, 190 },
    { 161, 165, 177, 181, 129, 133, 145, 149, 163, 167, 179, 183, 131, 135, 147, 151 },
    { 169, 173, 185, 189, 137, 141, 153, 157, 171, 175, 187, 191, 139, 143, 155, 159 },
    { 224, 228, 240, 244, 192, 196, 208, 212, 226, 230, 242, 246, 194, 198, 210, 214 },
    { 232, 236, 248, 252, 200, 204, 216, 220, 234, 238, 250, 254, 202, 206, 218, 222 },
    { 193, 197, 209, 213, 225, 229, 241, 245, 195, 199, 211, 215, 227, 231, 243, 247 },
    { 201, 205, 217, 221, 233, 237, 249, 253, 203, 207, 219, 223, 235, 239, 251, 255 },
};

static int TexelAt(int x, int y)
{
    const int pages = 2;                    /* 256 texels = 2 pages wide */
    int a = ((x / 128) + (y / 64) * pages) * 8192
          + BLOCK_8[(y % 64) / 16][(x % 128) / 16] * 256 + COLUMN_8[y % 16][x % 16];
    int page = a / 8192, block = (a % 8192) / 256, word = (a % 256) / 4;
    /* PSMCT32 block and column tables, inverted (bit patterns) */
    int bx = (block & 1) | ((block >> 1) & 2) | ((block >> 2) & 4);
    int by = ((block >> 1) & 1) | ((block >> 2) & 2);
    int cx = (word & 1) | ((word >> 1) & 2) | ((word >> 1) & 4);
    int cy = ((word >> 1) & 1) | ((word >> 3) & 6);
    int x32 = (page % pages) * 64 + bx * 8 + cx;
    int y32 = (page / pages) * 32 + by * 8 + cy;
    return 4 * (y32 * (TITLE_WIDTH / 2) + x32) + (a % 4);
}

static int Id(const unsigned char *t, int at)       { return (t[at] << 8) | t[at + 1]; }
static void SetId(unsigned char *t, int at, int id) { t[at] = id >> 8; t[at + 1] = id & 0xFF; }

/* texel n (row order) of the title texture */
static int TitleTexel(const unsigned char *title, int n)
{
    return title[TITLE_PIXEL_OFFSET + TexelAt(n % TITLE_WIDTH, n / TITLE_WIDTH)];
}

/* Writes half `half` of the title into an ARMAGEDDON texture, unless it's
 * already there. END_LOAD_TITLE's texels (row order) are: x0 (2 bytes), y0,
 * width (2), height, the black index, then the band (Wii font glyphs 1:1,
 * where it goes on the 512x64 pair of halves). Everything else is black. */
static void PutTitle(unsigned char *armageddon, const unsigned char *title, int half)
{
    int id_a = (Id(title, TEXTURE_ID_A) + 1 + half) & 0xFFFF;
    int id_b = (Id(title, TEXTURE_ID_B) + 1 + half) & 0xFFFF;
    int x0 = TitleTexel(title, 0) | (TitleTexel(title, 1) << 8), y0 = TitleTexel(title, 2);
    int w = TitleTexel(title, 3) | (TitleTexel(title, 4) << 8), h = TitleTexel(title, 5);
    int black = TitleTexel(title, 6);
    int x, y, i;

    if (Id(armageddon, TEXTURE_ID_A) == id_a && Id(armageddon, TEXTURE_ID_B) == id_b)
        return;
    for (y = 0; y < TITLE_HEIGHT; y++)
        for (x = 0; x < TITLE_WIDTH; x++) {
            int px = half * TITLE_WIDTH + x - x0, py = y - y0;     /* inside the band */
            armageddon[TITLE_PIXEL_OFFSET + TexelAt(x, y)] =
                (px >= 0 && px < w && py >= 0 && py < h) ? TitleTexel(title, 7 + py * w + px) : black;
        }
    for (i = 0; i < TITLE_PALETTE_SIZE; i++)
        armageddon[TITLE_PALETTE_OFFSET + i] = title[TITLE_PALETTE_OFFSET + i];
    SetId(armageddon, TEXTURE_ID_A, id_a);
    SetId(armageddon, TEXTURE_ID_B, id_b);
}

/*
 * Konquest arenas (scr_kq*.sec) have no ARMAGEDDON textures. Their title is
 * text, the scene string KONQUEST in the font FREEBOOTERUPDT, and that font
 * only has the letters it needs (no D or C). So in Endurance:
 *   - the string becomes just "K" (Endurance_StoreSceneString),
 *   - K's metrics become one glyph the size of the whole title, covering the
 *     top of the font texture,
 *   - the font texture gets the narrow copy of the title band (the second
 *     band in END_LOAD_TITLE, 256 wide) and the title's palette.
 * The font keeps a pointer to its metrics (0x002F7654), so changing the
 * loaded ones works as long as it happens before the text gets laid out,
 * which is why the string hook does it right away.
 *
 * Font metrics: 32 byte name, 5 floats, then 9 floats per character from
 * code 32: width, height, x pad, cell height, u0, u1, v0, v1, advance.
 */
#define FONT_ENTRY              7
#define KQ_FONT                 "FREEBOOTERUPDT"
#define KQ_FONT_METRICS         "FREEBOOTERUPDT_MET"
#define KQ_FONT_SIZE            256         /* 256x256 */
#define KQ_PALETTE_OFFSET       0x102D0     /* 0x250 + 256*256 + the same 0x80 of tags */
#define KQ_GLYPH                'K'
#define NARROW_WIDTH            256
#define KQ_GLYPH_WIDTH          256.0f      /* 1:1, same size as on other stages */
#define KQ_BAND_TOP             10          /* black rows above, so it sits where KONQUEST did */

static volatile int kq_title_wanted;

static void PutKqMetrics(float *met, const unsigned char *title)
{
    float *glyph = met + 8 + 5 + 9 * (KQ_GLYPH - 32);
    int h = KQ_BAND_TOP + (title ? TitleTexel(title, 5) : 30);
    float scale = KQ_GLYPH_WIDTH / NARROW_WIDTH;

    glyph[0] = KQ_GLYPH_WIDTH;
    glyph[1] = h * scale;
    glyph[2] = 0.0f;                        /* no pad, the band is the whole glyph */
    /* glyph[3] (cell height) stays as K's */
    glyph[4] = 0.0f;
    glyph[5] = 1.0f;
    glyph[6] = 0.0f;
    glyph[7] = (float)h / KQ_FONT_SIZE;
    glyph[8] = KQ_GLYPH_WIDTH;
}

static void PutKqTitle(unsigned char *font, const unsigned char *title)
{
    int id_a = (Id(title, TEXTURE_ID_A) + 3) & 0xFFFF;
    int id_b = (Id(title, TEXTURE_ID_B) + 3) & 0xFFFF;
    int w = TitleTexel(title, 3) | (TitleTexel(title, 4) << 8), h = TitleTexel(title, 5);
    int black = TitleTexel(title, 6);
    int narrow = 7 + w * h;                 /* where the narrow band starts */
    int x, y, i;

    if (Id(font, TEXTURE_ID_A) == id_a && Id(font, TEXTURE_ID_B) == id_b)
        return;
    for (y = 0; y < KQ_FONT_SIZE; y++)
        for (x = 0; x < KQ_FONT_SIZE; x++)
            font[TITLE_PIXEL_OFFSET + TexelAt(x, y)] =
                (y >= KQ_BAND_TOP && y < KQ_BAND_TOP + h) ?
                    TitleTexel(title, narrow + (y - KQ_BAND_TOP) * NARROW_WIDTH + x) : black;
    for (i = 0; i < TITLE_PALETTE_SIZE; i++)
        font[KQ_PALETTE_OFFSET + i] = title[TITLE_PALETTE_OFFSET + i];
    SetId(font, TEXTURE_ID_A, id_a);
    SetId(font, TEXTURE_ID_B, id_b);
}

static void PutKqFontTitle(void)
{
    const unsigned char *title = FindLoadedTexture(ANY_POOL, "END_LOAD_TITLE");
    unsigned char *font = FindLoadedTexture(LOADING_POOL, KQ_FONT);
    float *met = (float *)FindLoaded(LOADING_POOL, FONT_ENTRY, KQ_FONT_METRICS);

    if (met)
        PutKqMetrics(met, title);
    if (title && font)
        PutKqTitle(font, title);
}

/* Replaces the scene string store (0x002404A0) at 0x002F7F20, where a
 * scene's STRINGS get added by key. */
#define StoreSceneString        ((int (*)(void *table, const char *key, char *text))0x002404A0)

int Endurance_StoreSceneString(void *table, const char *key, char *text)
{
    if (GetGameMode() == GAME_MODE_ENDURANCE && key && text && SameName(key, "KONQUEST")) {
        text[0] = KQ_GLYPH;                 /* KONQUEST is 9 bytes, room to spare */
        text[1] = 0;
        kq_title_wanted = 1;
        PutKqFontTitle();
    }
    return StoreSceneString(table, key, text);
}

static volatile int load_title_running;

/* Runs every frame of the loading screen. The scene group loads whenever it
 * feels like it, so check every frame (and again if it reloads). */
static void LoadTitleProcess(void)
{
    while (load_title_running) {
        const unsigned char *title = FindLoadedTexture(ANY_POOL, "END_LOAD_TITLE");
        unsigned char *left = FindLoadedTexture(LOADING_POOL, "MKA_LEFT");
        unsigned char *right = FindLoadedTexture(LOADING_POOL, "MKA_RIGHT");
        if (title && left)
            PutTitle(left, title, 0);
        if (title && right)
            PutTitle(right, title, 1);
        if (kq_title_wanted)
            PutKqFontTitle();
        WaitFrames(1.0f);
    }
    for (;;)
        WaitFrames(1000.0f);
}

void Endurance_StartLoadTitle(void)
{
    kq_title_wanted = 0;
    load_title_running = 1;
    if (!CreateProcess(LOAD_TITLE_PROCESS, LOAD_TITLE_PRIORITY, LoadTitleProcess, 0, 0))
        load_title_running = 0;
}

void Endurance_EndLoadTitle(void)
{
    if (!load_title_running)
        return;
    load_title_running = 0;
    KillProcesses(LOAD_TITLE_PROCESS);
}

/* ---- the screens -------------------------------------------------------- */

static const char *ScreenOf(Player *player)
{
    if (player->character == CREATED_FIGHTER) {
        const char *const *set = CreatedFighterSet(player->side) ?
                                 CREATED_FIGHTER_SCREENS_1 : CREATED_FIGHTER_SCREENS_0;
        return set[Random(CREATED_FIGHTER_SCREEN_COUNT) & 0xFFFF];
    }
    return CHARACTER_TABLE[player->character].load_screen;
}

void Endurance_SetLoadScreens(char *loader)
{
    Player *player = endurance_run.player ? endurance_run.player : PLAYER_1;
    Player *cpu = endurance_run.cpu ? endurance_run.cpu : PLAYER_2;

    LOADER_SCREEN(loader, player->side) = ScreenOf(player);
    LOADER_SCREEN(loader, cpu->side) =
        cpu->character == BLAZE ? CHARACTER_TABLE[BLAZE].load_screen : LOAD_ENDURANCE;
    LOADER_STAGE_ART(loader) = STAGE_LOAD_ART(UpcomingStage());
    /* swap ARMAGEDDON for ENDURANCE like the Wii scenes do */
    Endurance_StartLoadTitle();
}
