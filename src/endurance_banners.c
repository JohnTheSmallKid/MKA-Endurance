/*
 * All the Endurance HUD stuff between opponents.
 *
 * PS2 keeps its own HUD (same as the Wii's anyway) with the Wii's
 * Endurance pieces added on top, using the Wii's art (added to gameart.ssf, with
 * the HUD art pool made bigger to fit it):
 *   0x801973B8  after a win, the opponents defeated number
 *               going into the counter             -> Endurance_ShowDefeated()
 *               after a loss, the results window   -> Endurance_ShowResults()
 *   0x801996D8  the ENDURANCE title card           -> Endurance_ShowTitleCard()
 *   0x8025293C  "rejuvenate"                       -> Endurance_StepRejuvenateText()
 *   0x80252BC0  next opponent's name on its banner
 *               with the announcer                 -> Endurance_ShowName()
 *   0x800D1570  more skulls under the life bar,
 *               laid out like the Wii              -> Endurance_DrawSkulls()
 */

#include "game.h"
#include "endurance.h"

/*
 * Memory for the Wii's Endurance art, only in Endurance fights.
 *
 * The game splits its memory into pools using "layouts" (0x005EC860, lists
 * of (pool id, sub-pool list, size) ending in -1), applied by 0x0019C550.
 * If a layout needs more than the budget (0x0069F100, the free heap at boot)
 * the whole thing gets skipped. Making layout 0 (boot and every
 * fight) bigger does exactly that, nothing loads at boot and the menus
 * break. So layout 0 stays as is, and Endurance fights
 * use a copy of it with one extra pool at the end. Pools both layouts share
 * stay put (0x0019C550 keeps the leading pools two layouts have in common)
 * so only the new one gets made, and the next different layout frees it.
 */
#define LAYOUTS                 ((const int **)0x005EC860)
#define ApplyLayout             ((void (*)(int index))0x0019C550)
#define CURRENT_LAYOUT_SLOT     (*(const int ***)0x0069F104)
#define MAX_LAYOUT_POOLS        16
#define MAX_SUB_POOLS           8
#define ENDURANCE_POOL_ID       0x60            /* game doesn't use this one */
#define ENDURANCE_ART_POOL      ((ENDURANCE_POOL_ID << 16) | ENDURANCE_POOL_ID)
#define POOL_BUDGET             (*(unsigned int *)0x0069F100)

/*
 * The art needs more than the budget has left (fonts, full size windows),
 * so the Endurance pool also borrows 256 KB from the CPU's fighter
 * model pool (pool 3 = P1 side, pool 4 = P2 side, sub-pool 0xD, 1600 KB).
 * Measured during Endurance fights, that sub-pool only ever holds
 * the fighter's model (<name>.sec) and its sh_<name>.sec. Biggest pair of
 * any Endurance opponent is Rain at 917 + 327 = 1244 KB, so 1344 KB still
 * leaves 100 KB spare. The CPU is never a Kreate-A-Fighter (they're
 * left out of the opponent list), so a player Kreate-A-Fighter, which loads
 * differently, keeps its whole pool. Total size doesn't change so the
 * budget isn't affected.
 */
#define ENDURANCE_POOL_SIZE     0x00095000      /* not counting the loan */
#define POOL_OF_SIDE(side)      ((side) ? 4 : 3)
#define BORROWED_SUB_POOL       0xD
#define BORROWED_SIZE           0x00040000

static int endurance_sub_pools[4] __attribute__((aligned(16))) = {
    ENDURANCE_POOL_ID, ENDURANCE_POOL_SIZE, -1, 0
};
static int borrowed_sub_pools[2 * MAX_SUB_POOLS + 2] __attribute__((aligned(16)));
static int endurance_layout[3 * (MAX_LAYOUT_POOLS + 2)] __attribute__((aligned(16)));
static const int *layout_0_pointer;
static int endurance_pool_made;         /* Endurance art pool exists */

/* fighter pool's sub-pool list with 0xD shrunk, 0 if it can't be */
static const int *ListWithLoan(const int *sub_pools)
{
    int i;
    for (i = 0; sub_pools[2 * i] != -1 && i < MAX_SUB_POOLS; i++) {
        borrowed_sub_pools[2 * i] = sub_pools[2 * i];
        borrowed_sub_pools[2 * i + 1] = sub_pools[2 * i + 1];
    }
    if (i == MAX_SUB_POOLS)
        return 0;
    borrowed_sub_pools[2 * i] = -1;
    borrowed_sub_pools[2 * i + 1] = 0;
    for (i = 0; borrowed_sub_pools[2 * i] != -1; i++) {
        if (borrowed_sub_pools[2 * i] == BORROWED_SUB_POOL &&
            borrowed_sub_pools[2 * i + 1] > BORROWED_SIZE) {
            borrowed_sub_pools[2 * i + 1] -= BORROWED_SIZE;
            return borrowed_sub_pools;
        }
    }
    return 0;
}

/*
 * The Wii's 2 Endurance fonts (its fonts 37 REJUVENATE and 38 OPTIMUS_RED,
 * for the "rejuvenate" word and "OPPONENTS DEFEATED" in the counter and
 * results window). They're in the Endurance art group.
 *
 * Font table at 0x005A1AF0 (30 entries, 24 bytes each: name, texture name,
 * metrics name, pool, then the texture and metrics once found) is full. So
 * Endurance fights borrow 2 Konquest only entries, 24 and 25. A font gets
 * looked up by name in its pool the first time text uses it (0x0016F574,
 * when +0x10 is 0), so a borrowed entry just needs its names and pool and
 * the found pointers cleared. The Konquest fonts get put back at any other
 * fight start and whenever the main menu loads (Konquest, the Krypt and
 * Motor Kombat are all reached from there).
 */
typedef struct FontEntry {
    const char *name, *texture, *metrics;
    int pool;
    void *found_texture, *found_metrics;
} FontEntry;

#define FONT_TABLE              ((FontEntry *)0x005A1AF0)
#define LENT_FONT_REJUVENATE    24      /* KONQUEST_REMUS18_GRN */
#define LENT_FONT_OPTIMUS_RED   25      /* KONQUEST_REMUS_NUMBER */

static const FontEntry endurance_fonts[2] = {
    { "REJUVENATE", "REJUVENATE", "REJUVENATE_MET", ENDURANCE_ART_POOL, 0, 0 },
    { "OPTIMUS_RED", "OPTIMUS_RED", "OPTIMUS_RED_MET", ENDURANCE_ART_POOL, 0, 0 },
};
static FontEntry konquest_fonts[2];
static int fonts_lent;

static void LendFonts(void)
{
    if (fonts_lent)
        return;
    konquest_fonts[0] = FONT_TABLE[LENT_FONT_REJUVENATE];
    konquest_fonts[1] = FONT_TABLE[LENT_FONT_OPTIMUS_RED];
    FONT_TABLE[LENT_FONT_REJUVENATE] = endurance_fonts[0];
    FONT_TABLE[LENT_FONT_OPTIMUS_RED] = endurance_fonts[1];
    fonts_lent = 1;
}

void Endurance_ReturnFonts(void)
{
    if (!fonts_lent)
        return;
    FONT_TABLE[LENT_FONT_REJUVENATE] = konquest_fonts[0];
    FONT_TABLE[LENT_FONT_OPTIMUS_RED] = konquest_fonts[1];
    FONT_TABLE[LENT_FONT_REJUVENATE].found_texture = 0;      /* force a fresh lookup */
    FONT_TABLE[LENT_FONT_REJUVENATE].found_metrics = 0;
    FONT_TABLE[LENT_FONT_OPTIMUS_RED].found_texture = 0;
    FONT_TABLE[LENT_FONT_OPTIMUS_RED].found_metrics = 0;
    fonts_lent = 0;
}

/* fight start's layout call (0x0016A5FC, always layout 0) */
void Endurance_ApplyLayout(int index)
{
    const int **slot = &LAYOUTS[index];
    const int *original = *slot;
    unsigned int pool_size = ENDURANCE_POOL_SIZE, total;
    int n = 0, may_borrow, borrowed_pool;

    endurance_pool_made = 0;
    if (index != 0 || GetGameMode() != GAME_MODE_ENDURANCE) {
        Endurance_ReturnFonts();
        ApplyLayout(index);
        return;
    }
    borrowed_pool = POOL_OF_SIDE(endurance_run.cpu->side);
    may_borrow = endurance_run.cpu->character != CREATED_FIGHTER;

    /* layout 0's pools (with the CPU's model sub-pool shrunk), then the Endurance one */
    total = 0;
    while (original[3 * n] != -1 && n < MAX_LAYOUT_POOLS) {
        const int *sub_pools = (const int *)original[3 * n + 1];
        int size = original[3 * n + 2];
        const int *with_loan;
        if (may_borrow && original[3 * n] == borrowed_pool && (with_loan = ListWithLoan(sub_pools))) {
            sub_pools = with_loan;
            size -= BORROWED_SIZE;
            pool_size += BORROWED_SIZE;
        }
        endurance_layout[3 * n] = original[3 * n];
        endurance_layout[3 * n + 1] = (int)sub_pools;
        endurance_layout[3 * n + 2] = size;
        total += size;
        n++;
    }
    endurance_sub_pools[1] = pool_size;
    endurance_layout[3 * n] = ENDURANCE_POOL_ID;
    endurance_layout[3 * n + 1] = (int)endurance_sub_pools;
    endurance_layout[3 * n + 2] = pool_size;
    endurance_layout[3 * n + 3] = -1;
    endurance_layout[3 * n + 4] = 0;
    endurance_layout[3 * n + 5] = 0;

    /* If it's over budget the game would skip the whole layout, so in that
     * case just do a normal fight without the Endurance art. */
    if (total + pool_size > POOL_BUDGET) {
        ApplyLayout(index);
        return;
    }
    /* If layout 0 is already the current one 0x0019C550 does nothing, so
     * make the current one look like a different slot holding layout 0.
     * That way the new pool gets added after the shared ones. */
    layout_0_pointer = original;
    if (CURRENT_LAYOUT_SLOT == slot)
        CURRENT_LAYOUT_SLOT = &layout_0_pointer;
    *slot = endurance_layout;
    ApplyLayout(index);
    *slot = original;       /* game sees the normal layout 0 again after */
    endurance_pool_made = 1;
    LendFonts();

    /* load the art now while the fight's loading, not when it first shows */
    Endurance_LoadArt();
}

/*
 * The Wii's Endurance art is its own group at the end of gameart.ssf, so
 * the game's HUD art (which the menus load too) is untouched. The game's
 * TOC for gameart.ssf (0x00610980) has no room for it so it gets its own:
 * the file's key, one entry (key, offset, size, filled in by the patcher),
 * then the end. Keys are (name, TOC, kind: 1 = art, 0).
 */
typedef struct ArchiveKey {
    const char *name;
    const void *table;
    int kind;
    int unused;
} ArchiveKey;

typedef struct ArtTable {
    const void *file_key;
    int unused[2];
    const ArchiveKey *key;
    int offset, size;
    int end[3];
} ArtTable;

#define GAMEART_FILE_KEY        ((const void *)0x005B4848)     /* "gameart.ssf" */
#define GAMEART_TABLE           ((void *)0x00610980)
#define SelectArchive           ((void (*)(void *table))0x0026F070)
#define LoadArchiveGroup        ((void (*)(int pool, const ArchiveKey *key, int flag))0x0019AA30)
#define FinishLoading           ((void (*)(int pool))0x0019B3E0)

extern const ArtTable Endurance_ArtToc;
static const ArchiveKey endurance_art_key = { "endurance.sec", &Endurance_ArtToc, 1, 0 };
const ArtTable Endurance_ArtToc __attribute__((used, aligned(16))) = {
    GAMEART_FILE_KEY, { 0, 0 }, &endurance_art_key, 0, 0, { 0, 0, 0 }
};

/*
 * Is a group loaded in this pool? The loader's pools (0x0069F10C) are a
 * list of (id, -, sub-pool count +8, -, -, sub-pools +20, next +24). A
 * sub-pool is 24 bytes (id, buffer, size, -, loaded groups +16). A loaded
 * group starts with its key and links on at +24.
 */
#define LOADER_POOLS            (*(char **)0x0069F10C)

static int IsLoaded(int pool, const ArchiveKey *key)
{
    char *p, *group;
    int i;

    for (p = LOADER_POOLS; p; p = *(char **)(p + 24)) {
        if (*(int *)p != (pool >> 16))
            continue;
        for (i = 0; i < *(int *)(p + 8); i++) {
            char *sub = *(char **)(p + 20) + 24 * i;
            if (*(int *)sub != (pool & 0xFFFF))
                continue;
            for (group = *(char **)(sub + 16); group; group = *(char **)(group + 24))
                if (*(const ArchiveKey **)group == key)
                    return 1;
        }
    }
    return 0;
}

/* Loads the Endurance art if it's not there yet (start of each Endurance
 * fight, it stays until you leave the fight). Same way fight start loads
 * the HUD art (0x0016A77C). */
void Endurance_LoadArt(void)
{
    if (!endurance_pool_made || IsLoaded(ENDURANCE_ART_POOL, &endurance_art_key))
        return;
    SelectArchive((void *)&Endurance_ArtToc);
    LoadArchiveGroup(ENDURANCE_ART_POOL, &endurance_art_key, 1);
    FinishLoading(ENDURANCE_ART_POOL);
    SelectArchive(GAMEART_TABLE);
}

/* ---- helpers ------------------------------------------------------------ */

#define ART_GROUP               ENDURANCE_ART_POOL      /* the Wii's 0x1000B, its HUD art */
#define ART_ID                  BANNER_SPRITE_ID        /* Wii 0x201D */
#define TEXT_ID                 0x2023
#define FONT_NAMES              19      /* REMUSEXT_28 (the Wii's font 26) */
/* The Wii's own fonts for these (37 REJUVENATE, 38 OPTIMUS_RED, the borrowed
 * entries, see LendFonts). Falls back to the name font if the Endurance art
 * isn't loaded (like with a Kreate-A-Fighter in the fight). */
#define FONT_COUNTER            (ArtReady() && fonts_lent ? LENT_FONT_OPTIMUS_RED : FONT_NAMES)
#define FONT_REJUVENATE         (ArtReady() && fonts_lent ? LENT_FONT_REJUVENATE : FONT_NAMES)
#define TEXT_LAYER              28

/* the Wii's Endurance sounds (see endurance_sounds.c) */
#define SOUND_DEFEATED          ENDURANCE_SOUND(0x9198A)
#define SOUND_TITLE_CARD        ENDURANCE_SOUND(0x9198C)
#define SOUND_RESULTS           SOUND_RESULTS_WINDOW
#define SOUND_REJUVENATE_TEXT   SOUND_REJUVENATE_WORD

/* the Wii's Endurance strings (its string table entries 63-81, English) */
static const char TEXT_OPPONENTS_DEFEATED[] = "opponents defeated";        /* 63 */
static const char TEXT_REJUVENATE[] = "rejuvenate";                        /* 80 */
static const char *const RATINGS[16] = {                                    /* 64-79 */
    "PATHETIC", "WEAKLING", "NOVICE", "AVERAGE", "RESPECTABLE", "IMPRESSIVE",
    "MOST IMPRESSIVE", "EXCELLENT", "OUTSTANDING", "EXCEPTIONAL", "SUPERIOR",
    "STUPENDOUS", "AMAZING", "UNBELIEVABLE", "IMMORTAL", "SUPREME"
};

typedef struct Shown {
    GameObject *object;
    int id;
} Shown;

static GameObject *StillShown(Shown *s)
{
    return (s->object && s->object->id == s->id) ? s->object : 0;
}

static GameObject *Show(Shown *s, GameObject *object)
{
    s->object = object;
    s->id = object ? object->id : 0;
    return object;
}

static void Hide(Shown *s)
{
    GameObject *object = StillShown(s);
    if (object)
        DestroyObject(object);
    s->object = 0;
    s->id = 0;
}

/* is the Endurance art loaded? (if not, nothing gets drawn but everything else still runs) */
static int ArtReady(void)
{
    return endurance_pool_made && IsLoaded(ENDURANCE_ART_POOL, &endurance_art_key);
}

static GameObject *ShowArt(Shown *s, const char *name, int layer)
{
    return Show(s, ArtReady() ? CreateSprite(ART_GROUP, ART_ID, name, 0, layer) : 0);
}

static void ArtAlpha(Shown *s, int alpha)
{
    GameObject *o = StillShown(s);
    if (o)
        SetSpriteAlpha(o, alpha < 0 ? 0 : alpha > 255 ? 255 : alpha);
}

static void TextAlpha(Shown *s, int alpha)
{
    GameObject *o = StillShown(s);
    if (o)
        TEXT_ALPHA(o) = alpha < 0 ? 0 : alpha > 255 ? 255 : alpha;
}

/* How much bigger each piece gets drawn than it's stored. Everything is
 * stored at the Wii's own size now so it's as sharp as the Wii. */
#define HALF_SIZE_STRETCH       2
#define FULL_SIZE               1
#define DIGIT_STRETCH           FULL_SIZE
#define WORD_STRETCH            FULL_SIZE
#define LOGO_STRETCH            FULL_SIZE
#define WINDOW_A_STRETCH        FULL_SIZE
#define WINDOW_B_STRETCH        FULL_SIZE

static int ArtWidth(GameObject *o)  { return IMAGE_WIDTH(SPRITE_IMAGE(o)); }
static int ArtHeight(GameObject *o) { return IMAGE_HEIGHT(SPRITE_IMAGE(o)); }

/* Scaled and centered on screen, moved down by `down` (the Wii's
 * x = w/2 - width/2 * scale, with its "scale" flag). */
static void CentreArt(GameObject *o, float scale, int down)
{
    SPRITE_SCALE_X(o) = scale;
    SPRITE_SCALE_Y(o) = scale;
    SPRITE_X(o) = (int)(SCREEN_WIDTH / 2 - ArtWidth(o) / 2 * scale);
    SPRITE_Y(o) = (int)(SCREEN_HEIGHT / 2 - ArtHeight(o) / 2 * scale) + down;
    SPRITE_FLAGS(o) |= SPRITE_SCALE_FROM_CENTRE;
}

/* Same thing for art that's padded or stored at a different size than the
 * Wii's. Placed using the Wii's size (width x height at scale 1) and drawn
 * `stretch` times bigger than it's stored. */
#define DIGIT_WIDTH             128     /* the Wii's END_NO* */
#define DIGIT_HEIGHT            256
#define LOGO_SIZE               256     /* the Wii's END_MKLOGO */

static void CentreSized(GameObject *o, int width, int height, float scale, int stretch, int down)
{
    SPRITE_SCALE_X(o) = scale * stretch;
    SPRITE_SCALE_Y(o) = scale * stretch;
    SPRITE_X(o) = (int)(SCREEN_WIDTH / 2 - width / 2 * scale);
    SPRITE_Y(o) = (int)(SCREEN_HEIGHT / 2 - height / 2 * scale) + down;
    SPRITE_FLAGS(o) |= SPRITE_SCALE_FROM_CENTRE;
}

/* "END_NO<digit>" */
static GameObject *ShowDigit(Shown *s, int digit, int layer)
{
    char name[] = "END_NO0";
    name[6] = (char)('0' + digit % 10);
    return ShowArt(s, name, layer);
}

/* ---- after a win, opponents defeated ----------------------------------- */

static Shown big_ones, big_tens, counter, counter_back, tab_a, tab_b, counter_text, word;
static float ones_from_x, ones_from_y, tens_from_x, tens_from_y;
static int word_frame, word_alpha;

/*
 * Wii 0x80196464. Wait 90 frames, then the number shows up big in the
 * middle of the screen (2 digits side by side) and the camera shakes.
 */
static void ShowBigNumber(int defeated)
{
    GameObject *ones, *tens = 0;

    WaitFrames(90.0f);
    PlaySound(SOUND_DEFEATED);
    /* On the Wii the announcer praises the win here with 1 of 5 random lines
     * (announcer clips 1-5: outstanding, excellent, well done, impressive,
     * superb). Confirmed on the Wii, the code picks 0x80001 + rand(5)
     * at 0x8019B120. Announcer banks are the same on both so the PS2 already
     * has these clips. */
    PlayAnnouncerAfter(ANNOUNCER_PRAISE + Random(ANNOUNCER_PRAISE_COUNT), PRAISE_DELAY);
    ShakeCamera(3, 0.03f);
    ones = ShowDigit(&big_ones, defeated % 10, 39);
    if (!ones)
        return;
    if (defeated / 10) {
        tens = ShowDigit(&big_tens, defeated / 10, 39);
        if (!tens) {
            Hide(&big_ones);
            return;
        }
    }
    CentreSized(ones, DIGIT_WIDTH, DIGIT_HEIGHT, 1.0f, DIGIT_STRETCH, 0);
    if (tens) {
        CentreSized(tens, DIGIT_WIDTH, DIGIT_HEIGHT, 1.0f, DIGIT_STRETCH, 0);
        SPRITE_X(tens) -= (int)(DIGIT_WIDTH * 0.5f);
        SPRITE_X(ones) += (int)(DIGIT_WIDTH * 0.5f);
        tens_from_x = (float)SPRITE_X(tens);
        tens_from_y = (float)SPRITE_Y(tens);
    }
    ones_from_x = (float)SPRITE_X(ones);
    ones_from_y = (float)SPRITE_Y(ones);
}

/*
 * The Wii's word over the number (0x8019713C, it's its own process there).
 * Centered, 82 up, stays 45 frames then fades 10 a frame. Stepped a
 * frame at a time here while the number's up.
 */
static void StartWord(void)
{
    GameObject *o = ShowArt(&word, "END_TEXT_WITH_WORD", 38);
    word_frame = 0;
    word_alpha = 255;
    if (o)
        CentreSized(o, 256, 64, 1.0f, WORD_STRETCH, -82);          /* the Wii's 256x64 */
}

static void StepWord(void)
{
    if (!StillShown(&word))
        return;
    if (++word_frame <= 45)
        return;
    word_alpha -= 10;
    if (word_alpha <= 0) {
        Hide(&word);
        return;
    }
    ArtAlpha(&word, word_alpha);
}

/*
 * Wii 0x80196A38. The counter fades in at the bottom left while the number
 * shrinks (to a quarter) into it, over 30 frames.
 *
 * Positions are the Wii's, just shifted by COUNTER_DROP. At the Wii's
 * height the banner sat right on the skulls under the life bar. Bigger y
 * draws higher on PS2 so the shift is negative.
 */
#define COUNTER_DROP            (-35)
/* The Wii's x positions are for a 640 wide screen. The game's widescreen
 * setting makes it 704 (SCREEN_WIDTH, checked over PINE) and the HUD lays
 * out from the middle, so shift over by half the difference. */
#define WIDE_SHIFT              ((SCREEN_WIDTH - 640) / 2)
static void MoveNumberToCounter(void)
{
    GameObject *a, *back, *o;
    int i;

    if ((o = ShowArt(&counter, "END_COUNTER", 39))) {
        SPRITE_X(o) = 40 + WIDE_SHIFT;
        SPRITE_Y(o) = 240 + COUNTER_DROP;
    }
    if ((back = ShowArt(&counter_back, "END_BLKBG", 39))) {
        SPRITE_X(back) = 116 + WIDE_SHIFT;
        SPRITE_Y(back) = 293 + COUNTER_DROP;
    }
    if ((a = ShowArt(&tab_a, "END_TAB_A", 38))) {
        SPRITE_X(a) = 212 + WIDE_SHIFT;
        SPRITE_Y(a) = 348 + COUNTER_DROP;
    }
    if ((o = ShowArt(&tab_b, "END_TAB_B", 37)) && a) {
        SPRITE_X(o) = SPRITE_X(a) + ArtWidth(a);
        SPRITE_Y(o) = SPRITE_Y(a);
    }
    if (back)
        Show(&counter_text, CreateTextLeft(TEXT_ID, FONT_COUNTER, TEXT_OPPONENTS_DEFEATED,
                                           SPRITE_X(back) + 24, SPRITE_Y(back) + 22, TEXT_LAYER));
    ArtAlpha(&counter, 0);
    ArtAlpha(&counter_back, 0);
    ArtAlpha(&tab_a, 0);
    ArtAlpha(&tab_b, 0);
    TextAlpha(&counter_text, 0);

    for (i = 0; i < 30; i++) {
        float t = i / 30.0f;
        float scale = -0.75f * t + 1.0f;
        GameObject *ones = StillShown(&big_ones), *tens = StillShown(&big_tens);
        if (ones) {
            SPRITE_SCALE_X(ones) = scale * DIGIT_STRETCH;
            SPRITE_SCALE_Y(ones) = scale * DIGIT_STRETCH;
            SPRITE_X(ones) = (int)(((tens ? 74.0f : 62.0f) + WIDE_SHIFT - ones_from_x) * t + ones_from_x);
            SPRITE_Y(ones) = (int)((292.0f + COUNTER_DROP - ones_from_y) * t + ones_from_y);
        }
        if (tens) {
            SPRITE_SCALE_X(tens) = scale * DIGIT_STRETCH;
            SPRITE_SCALE_Y(tens) = scale * DIGIT_STRETCH;
            SPRITE_X(tens) = (int)((50.0f + WIDE_SHIFT - tens_from_x) * t + tens_from_x);
            SPRITE_Y(tens) = (int)((292.0f + COUNTER_DROP - tens_from_y) * t + tens_from_y);
        }
        ArtAlpha(&counter, (int)(255 * t));
        ArtAlpha(&counter_back, (int)(255 * t));
        ArtAlpha(&tab_a, (int)(255 * t));
        ArtAlpha(&tab_b, (int)(255 * t));
        TextAlpha(&counter_text, (int)(255 * t));
        StepWord();
        WaitFrames(1.0f);
    }
}

/* Wii 0x80196E48, everything fades out over 30 frames and goes away */
static void FadeOutCounter(void)
{
    int i;
    for (i = 30; i >= 0; i--) {
        int alpha = (int)(255 * (i / 30.0f));
        ArtAlpha(&counter, alpha);
        ArtAlpha(&counter_back, alpha);
        ArtAlpha(&tab_a, alpha);
        ArtAlpha(&tab_b, alpha);
        TextAlpha(&counter_text, alpha);
        ArtAlpha(&big_ones, alpha);
        ArtAlpha(&big_tens, alpha);
        WaitFrames(1.0f);
    }
    Hide(&big_ones);
    Hide(&big_tens);
    Hide(&counter);
    Hide(&counter_back);
    Hide(&tab_a);
    Hide(&tab_b);
    Hide(&counter_text);
    Hide(&word);
}

/*
 * After a win, from the Wii's win sequence (0x801973B8). The number, its
 * word, 75 frames, into the counter, 90 frames, camera back, fade out.
 * Winner does their win pose during all this.
 */
void Endurance_ShowDefeated(int defeated)
{
    int i;

    ShowBigNumber(defeated);
    StartWord();
    for (i = 0; i < 75; i++) {
        StepWord();
        WaitFrames(1.0f);
    }
    MoveNumberToCounter();
    for (i = 0; i < 90; i++) {
        StepWord();
        WaitFrames(1.0f);
    }
    SetCameraMode(0, DO_NOTHING, 1);
    FadeOutCounter();
}

/* ---- after a loss, the results window ---------------------------------- */

static int kahn_taunt;                  /* which Shao Kahn taunt is next */
static int kahn_start_line;             /* which "prepare to die" line is next */

/*
 * Wii 0x801973B8 when you lose. 90 frames, then the results window with how
 * many opponents you beat, 110 frames, then your rating, 240 frames.
 */
void Endurance_ShowResults(int defeated, int opponent_index)
{
    Shown window_a = { 0, 0 }, window_b = { 0, 0 }, results_tab_a = { 0, 0 }, results_tab_b = { 0, 0 };
    Shown label = { 0, 0 }, ones_s = { 0, 0 }, tens_s = { 0, 0 }, rating = { 0, 0 };
    GameObject *a, *b, *ta, *tb, *text, *ones, *tens = 0;
    int rating_index = defeated < 15 ? defeated : 15;

    (void)opponent_index;
    WaitFrames(90.0f);
    PlaySound(SOUND_RESULTS);
    if (Endurance_ImpossibleRun()) {    /* Impossible only, different taunt every time you die */
        PlaySound(SOUND_KAHN(KAHN_FIRST_TAUNT + kahn_taunt));
        kahn_taunt = (kahn_taunt + 1) % KAHN_TAUNTS;
    }
    a = ShowArt(&window_a, "END_BIGWINDOW_A", 39);
    b = ShowArt(&window_b, "END_BIGWINDOW_B", 39);
    ta = ShowArt(&results_tab_a, "END_TAB_A", 38);
    tb = ShowArt(&results_tab_b, "END_TAB_B", 37);
    if (a && b) {
        int width_a = ArtWidth(a) * WINDOW_A_STRETCH, height_a = ArtHeight(a) * WINDOW_A_STRETCH;
        SPRITE_SCALE_X(a) = WINDOW_A_STRETCH;
        SPRITE_SCALE_Y(a) = WINDOW_A_STRETCH;
        SPRITE_Y(a) = (int)(40.0f + (SCREEN_HEIGHT * 0.5f - height_a * 0.5f));
        SPRITE_Y(b) = SPRITE_Y(a);
        SPRITE_X(a) = (int)(-2.0f + (SCREEN_WIDTH * 0.5f - width_a * 0.5f) - 12.0f);
        SPRITE_X(b) = SPRITE_X(a) + width_a;
        SPRITE_SCALE_X(b) = WINDOW_B_STRETCH;
        SPRITE_SCALE_Y(b) = WINDOW_B_STRETCH;
        if (ta && tb) {
            SPRITE_X(ta) = (int)(SCREEN_HEIGHT * 0.5f) - 6 + WIDE_SHIFT;   /* yes the Wii really uses the height here */
            SPRITE_Y(ta) = 129 + SPRITE_Y(a);
            SPRITE_X(tb) = SPRITE_X(ta) + ArtWidth(ta);
            SPRITE_Y(tb) = SPRITE_Y(ta);
        }
    }
    text = Show(&label, CreateTextCentred(TEXT_ID, FONT_COUNTER, TEXT_OPPONENTS_DEFEATED,
                                          (int)(SCREEN_WIDTH * 0.5f), (int)(SCREEN_HEIGHT * 0.5f + 3.0f), TEXT_LAYER));
    ones = ShowDigit(&ones_s, defeated % 10, 37);
    if (defeated / 10) {
        tens = ShowDigit(&tens_s, defeated / 10, 37);
        if (!tens)
            Hide(&ones_s), ones = 0;
    }
    if (ones) {
        CentreSized(ones, DIGIT_WIDTH, DIGIT_HEIGHT, 0.25f, DIGIT_STRETCH, 100);
        if (tens) {
            CentreSized(tens, DIGIT_WIDTH, DIGIT_HEIGHT, 0.25f, DIGIT_STRETCH, 100);
            SPRITE_X(ones) += 12;
            SPRITE_X(tens) -= 12;
        }
    }
    WaitFrames(110.0f);
    Show(&rating, CreateTextCentred(TEXT_ID, FONT_NAMES, RATINGS[rating_index], SCREEN_WIDTH / 2,
                                    (text ? TEXT_Y(text) : SCREEN_HEIGHT / 2) - 32, TEXT_LAYER));
    WaitFrames(240.0f);
    Hide(&window_a);
    Hide(&window_b);
    Hide(&results_tab_a);
    Hide(&results_tab_b);
    Hide(&label);
    Hide(&ones_s);
    Hide(&tens_s);
    Hide(&rating);
}

/* ---- title card (first opponent) --------------------------------------- */

/*
 * Wii 0x801996D8. ENDURANCE over the MK logo grows from nothing over 30
 * frames, stays 60, fades out 4 a frame, then the first opponent's name.
 *
 * Same as the Wii (0x80191F88 starts 0x801996D8 as a process before the
 * round starts), the card runs as its own process during the round's intro
 * camera and the fight banner (name, FIGHT!) waits for it to finish. The
 * Endurance art has to be loaded by then (it loads with the fight).
 */
#define TITLE_CARD_PROCESS      0x7E01      /* game never uses this id */
#define TITLE_CARD_PRIORITY     32          /* same as the Wii */
#define TITLE_CARD_TIMEOUT      200         /* max frames the banner waits (card is ~155) */
static volatile int title_card_state;      /* 0 none, 1 running, 2 done */

static void TitleCardProcess(void)
{
    Endurance_ShowTitleCard(0);
    title_card_state = 2;
    for (;;)
        WaitFrames(1000.0f);
}

void Endurance_StartTitleCard(void)
{
    title_card_state = CreateProcess(TITLE_CARD_PROCESS, TITLE_CARD_PRIORITY, TitleCardProcess, 0, 0) ? 1 : 0;
}

/* fight banner calls this. 1 if the card ran (if it's still running, waits for it) */
int Endurance_FinishTitleCard(void)
{
    int frames = 0;

    if (!title_card_state)
        return 0;
    while (title_card_state == 1 && frames++ < TITLE_CARD_TIMEOUT)
        WaitFrames(1.0f);
    KillProcesses(TITLE_CARD_PROCESS);
    title_card_state = 0;
    return 1;
}

void Endurance_ShowTitleCard(Player *opponent)
{
    Shown title = { 0, 0 }, logo = { 0, 0 };
    GameObject *t = ShowArt(&title, "ENDURANCE", 39);
    GameObject *l = ShowArt(&logo, "END_MKLOGO", 39);
    int i, alpha;

    PlaySound(SOUND_TITLE_CARD);
    if (!t || !l) {
        Hide(&title);
        Hide(&logo);
        if (opponent)
            Endurance_ShowName(opponent, 40, 60);
        return;
    }
    CentreArt(t, 0.0f, -50);
    CentreSized(l, LOGO_SIZE, LOGO_SIZE, 0.0f, LOGO_STRETCH, 20);
    for (i = 1; i <= 30; i++) {
        float scale = i / 30.0f;
        if ((t = StillShown(&title)))
            CentreArt(t, scale, -50);
        if ((l = StillShown(&logo)))
            CentreSized(l, LOGO_SIZE, LOGO_SIZE, scale, LOGO_STRETCH, 20);
        WaitFrames(1.0f);
    }
    /* Impossible run starting, Shao Kahn says "prepare to die" or "you will die" (takes turns) */
    if (Endurance_ImpossibleRun()) {
        PlaySound(SOUND_KAHN(kahn_start_line));
        kahn_start_line = (kahn_start_line + 1) % KAHN_START_LINES;
    }
    WaitFrames(60.0f);
    for (alpha = 255; alpha > 0; alpha -= 4) {
        ArtAlpha(&title, alpha);
        ArtAlpha(&logo, alpha);
        WaitFrames(1.0f);
    }
    Hide(&title);
    Hide(&logo);
    if (opponent)
        Endurance_ShowName(opponent, 40, 60);
}

/* ---- life bar flashing white ------------------------------------------- */

/*
 * Once the Rejuvenate text finishes growing, the Wii flashes your life bar
 * white (0x8025293C calls 0x800D1B50(2, 15)). A BAR_WHITE sprite over the
 * green bar fades in and out (triangle wave, 15 frames each, peak 255)
 * until frame count / 15 goes past 2. The life bar update (0x800D1D58)
 * copies the green bar's corners onto it every frame so it always covers
 * exactly how much health you have.
 *
 * PS2's HUD has no BAR_WHITE (the Wii's is in the Endurance art) and
 * no flash, so it's done here off the Rejuvenate text. PS2 green bars:
 * 0x00198600 keeps P1's at gp-0x5CF8 and P2's at gp-0x5D00 (object, id).
 * A sprite's image (+0x34) holds the 4 corners (x, y at +0x00, +0x14,
 * +0x28, +0x3C) and +0x50 = "changed".
 */
#define GREEN_BAR(side)         ((SavedObject *)((side) ? 0x0064E3F0 : 0x0064E3F8))
#define BAR_FLASH_LAYER         0x17    /* the Wii's, in front of the green bar (0x18) */
#define BAR_FLASH_PERIOD        15
#define BAR_FLASH_REPEATS       2
#define BAR_FLASH_PEAK          255.0f
#define IMAGE_CORNER_X(image, n)    (*(float *)((image) + 0x14 * (n)))
#define IMAGE_CORNER_Y(image, n)    (*(float *)((image) + 0x14 * (n) + 4))
#define IMAGE_CHANGED(image)        (*(int *)((image) + 0x50))

static Shown bar_white;
static int bar_flash_frame;             /* 0 = not flashing */

static void StartBarFlash(void)
{
    GameObject *o = ShowArt(&bar_white, "BAR_WHITE", BAR_FLASH_LAYER);
    if (!o)
        return;
    SetSpriteAlpha(o, 0);
    bar_flash_frame = 1;
}

static void StepBarFlash(void)
{
    GameObject *white = StillShown(&bar_white);
    GameObject *green = StillValid(GREEN_BAR(endurance_run.player->side));
    int phase, half = BAR_FLASH_PERIOD / 2, corner;
    float level;

    if (!bar_flash_frame)
        return;
    if (!white || !green || bar_flash_frame / BAR_FLASH_PERIOD > BAR_FLASH_REPEATS) {
        Hide(&bar_white);
        bar_flash_frame = 0;
        return;
    }
    /* sit right on the green bar, same length as it is right now */
    for (corner = 0; corner < 4; corner++) {
        IMAGE_CORNER_X(SPRITE_IMAGE(white), corner) = IMAGE_CORNER_X(SPRITE_IMAGE(green), corner);
        IMAGE_CORNER_Y(SPRITE_IMAGE(white), corner) = IMAGE_CORNER_Y(SPRITE_IMAGE(green), corner);
    }
    IMAGE_CHANGED(SPRITE_IMAGE(white)) = 1;

    /* fade in for the first half of each period, out for the second */
    phase = bar_flash_frame % BAR_FLASH_PERIOD;
    if (phase < half)
        level = (float)phase / half;
    else
        level = 2.0f - (float)phase / half;
    SetSpriteAlpha(white, (int)(BAR_FLASH_PEAK * level));
    bar_flash_frame++;
}

/* ---- "rejuvenate" ------------------------------------------------------ */

/*
 * Wii 0x8025293C. On the Wii the Rejuvenate script starts it at its flash
 * (70 frames in). The PS2 script can't do that, so the Rejuvenate code
 * steps it every frame instead. Word grows over 15 frames, stays 50, fades
 * out 4 a frame.
 */
#define REJUVENATE_TEXT_AT      70

static Shown rejuvenate_text;
static int rejuvenate_frame, rejuvenate_alpha;

void Endurance_StartRejuvenateText(void)
{
    Hide(&rejuvenate_text);
    Hide(&bar_white);
    bar_flash_frame = 0;
    rejuvenate_frame = 0;
    rejuvenate_alpha = 255;
}

/* one frame of it, returns 0 when it's over */
int Endurance_StepRejuvenateText(void)
{
    GameObject *o;
    int f = ++rejuvenate_frame;

    StepBarFlash();
    if (f < REJUVENATE_TEXT_AT)
        return 1;
    if (f == REJUVENATE_TEXT_AT) {
        PlaySound(SOUND_REJUVENATE_TEXT);
        Show(&rejuvenate_text, CreateTextCentred(TEXT_ID, FONT_REJUVENATE, TEXT_REJUVENATE,
                                                 SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, TEXT_LAYER));
    }
    if (!(o = StillShown(&rejuvenate_text)))
        return 0;
    if (f < REJUVENATE_TEXT_AT + 15) {
        float scale = (f - REJUVENATE_TEXT_AT) / 15.0f;
        SetTextScale(o, scale, scale);
        return 1;
    }
    if (f == REJUVENATE_TEXT_AT + 15) {
        SetTextScale(o, 1.0f, 1.0f);
        StartBarFlash();                /* Wii does it right after the text finishes growing */
    }
    if (f < REJUVENATE_TEXT_AT + 15 + 50)
        return 1;
    rejuvenate_alpha -= 4;
    if (rejuvenate_alpha <= 0) {
        Hide(&rejuvenate_text);
        return 0;
    }
    TEXT_ALPHA(o) = rejuvenate_alpha;
    return 1;
}

/* ---- next opponent's name ---------------------------------------------- */

/* The announcer saying this fighter's name. Read the same way the Wii does
 * (fighter +0xC80 -> +0x68). The PS2's own "<name> wins" is at +0x6C. */
static int NameSound(Fighter *fighter)
{
    char *info = fighter ? *(char **)((char *)fighter + 0xC80) : 0;
    return info ? *(int *)(info + 0x68) : 0;
}

#define NAME_LAYER              28
#define FRAME_LAYER             39

/*
 * Next opponent's name on its banner (NAMEFRAME, the Wii's art) with the
 * announcer saying it. Wii 0x80252BC0: wait, name + sound, hold, then it
 * all fades out.
 */
#define NAME_FADE_STEP          8

void Endurance_ShowName(Player *player, int wait_before, int hold)
{
    Shown text, frame_a, frame_b;
    GameObject *a, *b;
    int sound, alpha;

    WaitFrames((float)wait_before);
    sound = NameSound(player->fighter);
    if (sound)
        PlaySound(sound);
    Show(&text, CreateTextCentred(TEXT_ID, FONT_NAMES, CHARACTER_NAMES[player->character * CHARACTER_NAMES_STRIDE],
                                  SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2 - 2, NAME_LAYER));   /* Wii: 238 of 480 */
    b = ShowArt(&frame_b, "NAMEFRAME_B", FRAME_LAYER);
    a = ShowArt(&frame_a, "NAMEFRAME_A", FRAME_LAYER);
    if (a)
        SPRITE_Y(a) = (int)(SCREEN_HEIGHT / 2 - IMAGE_HEIGHT(SPRITE_IMAGE(a)) * 0.5f);   /* Wii: 240 */
    if (a && b) {
        int x = (int)((SCREEN_WIDTH / 2 - 160.0f) + IMAGE_WIDTH(SPRITE_IMAGE(a)));
        SPRITE_X(b) = x;
        SPRITE_Y(b) = SPRITE_Y(a);
        SPRITE_X(a) = x - IMAGE_WIDTH(SPRITE_IMAGE(a));
    }
    WaitFrames((float)hold);
    /* Wii fades 4 a frame (64 frames), twice as fast here so FIGHT! comes sooner */
    for (alpha = 255; alpha > 0; alpha = alpha > NAME_FADE_STEP ? alpha - NAME_FADE_STEP : 0) {
        GameObject *o;
        if ((o = StillShown(&text)))
            TEXT_ALPHA(o) = alpha;
        if ((o = StillShown(&frame_b)))
            SetSpriteAlpha(o, alpha);
        if ((o = StillShown(&frame_a)))
            SetSpriteAlpha(o, alpha);
        WaitFrames(1.0f);
    }
    Hide(&text);
    Hide(&frame_b);
    Hide(&frame_a);
}
/* ---- skulls ------------------------------------------------------------ */

/*
 * Skulls under the life bar, one per opponent beaten. PS2 only has room for
 * 3 a side, so in Endurance they're drawn like the Wii (0x800D1570): a bit
 * smaller, 20 apart, 8 in the first row and 12 in each row above. Position
 * comes from the PS2's own skull refresh (0x00197EF0) which already handles
 * widescreen.
 */
#define MAX_ENDURANCE_SKULLS    16
#define SKULL_SPRITE_ID         0x2022
#define SKULL_LAYER             21

typedef struct SavedSkull {
    GameObject *object;
    int id;
} SavedSkull;

static SavedSkull skulls[2][MAX_ENDURANCE_SKULLS];

static void RemoveSkulls(int side)
{
    int i;
    for (i = 0; i < MAX_ENDURANCE_SKULLS; i++) {
        SavedSkull *s = &skulls[side][i];
        if (s->object && s->object->id == s->id)
            DestroyObject(s->object);
        s->object = 0;
        s->id = 0;
    }
}

/* The game tears down its own skulls with the HUD, these stay up until
 * removed, so beating Blaze would leave them over your ending */
void Endurance_RemoveAllSkulls(void)
{
    RemoveSkulls(0);
    RemoveSkulls(1);
}

void Endurance_DrawSkulls(Player *player, int x, int y, int flipped)
{
    int side = player->side ? 1 : 0;
    int start_x = x, row = 0, in_row = 0, row_y = 0, i, n = player->round_wins;
    int flags = (flipped ? 0x04 : 0) | 0x10;            /* same as the PS2's (0x00198030) */

    RemoveSkulls(side);
    if (n > MAX_ENDURANCE_SKULLS)
        n = MAX_ENDURANCE_SKULLS;
    for (i = 0; i < n; i++) {
        GameObject *s = CreateSprite(BANNER_SPRITE_GROUP, SKULL_SPRITE_ID, "BAR_SKULL", flags, SKULL_LAYER);
        int per_row = row ? 12 : 8;
        if (!s)
            continue;
        SPRITE_SCALE_X(s) = 0.8f;
        SPRITE_SCALE_Y(s) = 0.8f;
        if (in_row >= per_row) {
            x = start_x;
            in_row = 0;
            row_y += 16;
            row++;
        }
        SPRITE_X(s) = x;
        SPRITE_Y(s) = y - row_y;
        skulls[side][i].object = s;
        skulls[side][i].id = s->id;
        x += player->side ? 20 : -20;
        in_row++;
    }
}

/* the skull refresh's 2 calls (0x00197FE0 / 0x00198008) to the PS2's skull
 * drawer (0x00198030), which only fits 3 a side */
#define DrawSkullsNormally      ((void (*)(Player *player, int slot, int x, int y, int flipped))0x00198030)

void Endurance_SkullsHook(Player *player, int slot, int x, int y, int flipped)
{
    if (GetGameMode() == GAME_MODE_ENDURANCE)
        Endurance_DrawSkulls(player, x, y, flipped);
    else
        DrawSkullsNormally(player, slot, x, y, flipped);
}
