#include "game.h"
#include "endurance.h"

#define LAYOUTS                 ((const int **)0x005EC860)
#define ApplyLayout             ((void (*)(int index))0x0019C550)
#define CURRENT_LAYOUT_SLOT     (*(const int ***)0x0069F104)
#define MAX_LAYOUT_POOLS        16
#define MAX_SUB_POOLS           8
#define ENDURANCE_POOL_ID       0x60
#define ENDURANCE_ART_POOL      ((ENDURANCE_POOL_ID << 16) | ENDURANCE_POOL_ID)
#define POOL_BUDGET             (*(unsigned int *)0x0069F100)

#define ENDURANCE_POOL_SIZE     0x00095000
#define POOL_OF_SIDE(side)      ((side) ? 4 : 3)
#define BORROWED_SUB_POOL       0xD
#define BORROWED_SIZE           0x00040000

static int endurance_sub_pools[4] __attribute__((aligned(16))) = {
    ENDURANCE_POOL_ID, ENDURANCE_POOL_SIZE, -1, 0
};
static int borrowed_sub_pools[2 * MAX_SUB_POOLS + 2] __attribute__((aligned(16)));
static int endurance_layout[3 * (MAX_LAYOUT_POOLS + 2)] __attribute__((aligned(16)));
static const int *layout_0_pointer;
static int endurance_pool_made;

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

typedef struct FontEntry {
    const char *name, *texture, *metrics;
    int pool;
    void *found_texture, *found_metrics;
} FontEntry;

#define FONT_TABLE              ((FontEntry *)0x005A1AF0)
#define LENT_FONT_REJUVENATE    24
#define LENT_FONT_OPTIMUS_RED   25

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
    FONT_TABLE[LENT_FONT_REJUVENATE].found_texture = 0;
    FONT_TABLE[LENT_FONT_REJUVENATE].found_metrics = 0;
    FONT_TABLE[LENT_FONT_OPTIMUS_RED].found_texture = 0;
    FONT_TABLE[LENT_FONT_OPTIMUS_RED].found_metrics = 0;
    fonts_lent = 0;
}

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

    if (total + pool_size > POOL_BUDGET) {
        ApplyLayout(index);
        return;
    }
    layout_0_pointer = original;
    if (CURRENT_LAYOUT_SLOT == slot)
        CURRENT_LAYOUT_SLOT = &layout_0_pointer;
    *slot = endurance_layout;
    ApplyLayout(index);
    *slot = original;
    endurance_pool_made = 1;
    LendFonts();

    Endurance_LoadArt();
}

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

#define GAMEART_FILE_KEY        ((const void *)0x005B4848)
#define GAMEART_TABLE           ((void *)0x00610980)
#define LoadArchiveGroup        ((void (*)(int pool, const ArchiveKey *key, int flag))0x0019AA30)

extern const ArtTable Endurance_ArtToc;
static const ArchiveKey endurance_art_key = { "endurance.sec", &Endurance_ArtToc, 1, 0 };
const ArtTable Endurance_ArtToc __attribute__((used, aligned(16))) = {
    GAMEART_FILE_KEY, { 0, 0 }, &endurance_art_key, 0, 0, { 0, 0, 0 }
};

static int IsLoaded(int pool, const ArchiveKey *key)
{
    char *p, *group;
    int i;

    for (p = LOADED_FILES; p; p = *(char **)(p + 24)) {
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

void Endurance_LoadArt(void)
{
    if (!endurance_pool_made || IsLoaded(ENDURANCE_ART_POOL, &endurance_art_key))
        return;
    SelectArchive((void *)&Endurance_ArtToc);
    LoadArchiveGroup(ENDURANCE_ART_POOL, &endurance_art_key, 1);
    FinishLoading(ENDURANCE_ART_POOL);
    SelectArchive(GAMEART_TABLE);
}

#define ART_GROUP               ENDURANCE_ART_POOL
#define ART_ID                  BANNER_SPRITE_ID
#define TEXT_ID                 0x2023
#define FONT_NAMES              19
#define FONT_COUNTER            (ArtReady() && fonts_lent ? LENT_FONT_OPTIMUS_RED : FONT_NAMES)
#define FONT_REJUVENATE         (ArtReady() && fonts_lent ? LENT_FONT_REJUVENATE : FONT_NAMES)
#define TEXT_LAYER              28

#define SOUND_DEFEATED          ENDURANCE_SOUND(0x9198A)
#define SOUND_TITLE_CARD        ENDURANCE_SOUND(0x9198C)
#define SOUND_RESULTS           SOUND_RESULTS_WINDOW
#define SOUND_REJUVENATE_TEXT   SOUND_REJUVENATE_WORD

static const char TEXT_OPPONENTS_DEFEATED[] = "opponents defeated";
static const char TEXT_REJUVENATE[] = "rejuvenate";
static const char *const RATINGS[16] = {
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

#define FULL_SIZE               1
#define DIGIT_STRETCH           FULL_SIZE
#define WORD_STRETCH            FULL_SIZE
#define LOGO_STRETCH            FULL_SIZE
#define WINDOW_A_STRETCH        FULL_SIZE
#define WINDOW_B_STRETCH        FULL_SIZE

static int ArtWidth(GameObject *o)  { return IMAGE_WIDTH(SPRITE_IMAGE(o)); }
static int ArtHeight(GameObject *o) { return IMAGE_HEIGHT(SPRITE_IMAGE(o)); }

static void CentreArt(GameObject *o, float scale, int down)
{
    SPRITE_SCALE_X(o) = scale;
    SPRITE_SCALE_Y(o) = scale;
    SPRITE_X(o) = (int)(SCREEN_WIDTH / 2 - ArtWidth(o) / 2 * scale);
    SPRITE_Y(o) = (int)(SCREEN_HEIGHT / 2 - ArtHeight(o) / 2 * scale) + down;
    SPRITE_FLAGS(o) |= SPRITE_SCALE_FROM_CENTRE;
}

#define DIGIT_WIDTH             128
#define DIGIT_HEIGHT            256
#define LOGO_SIZE               256

static void CentreSized(GameObject *o, int width, int height, float scale, int stretch, int down)
{
    SPRITE_SCALE_X(o) = scale * stretch;
    SPRITE_SCALE_Y(o) = scale * stretch;
    SPRITE_X(o) = (int)(SCREEN_WIDTH / 2 - width / 2 * scale);
    SPRITE_Y(o) = (int)(SCREEN_HEIGHT / 2 - height / 2 * scale) + down;
    SPRITE_FLAGS(o) |= SPRITE_SCALE_FROM_CENTRE;
}

static GameObject *ShowDigit(Shown *s, int digit, int layer)
{
    char name[] = "END_NO0";
    name[6] = (char)('0' + digit % 10);
    return ShowArt(s, name, layer);
}

static Shown big_ones, big_tens, counter, counter_back, tab_a, tab_b, counter_text, word;
static float ones_from_x, ones_from_y, tens_from_x, tens_from_y;
static int word_frame, word_alpha;

static void ShowBigNumber(int defeated)
{
    GameObject *ones, *tens = 0;

    WaitFrames(90.0f);
    PlaySound(SOUND_DEFEATED);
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

static void StartWord(void)
{
    GameObject *o = ShowArt(&word, "END_TEXT_WITH_WORD", 38);
    word_frame = 0;
    word_alpha = 255;
    if (o)
        CentreSized(o, 256, 64, 1.0f, WORD_STRETCH, -82);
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

#define COUNTER_DROP            (-35)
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

static int kahn_taunt;
static int kahn_start_line;

void Endurance_ShowResults(int defeated, int opponent_index)
{
    Shown window_a = { 0, 0 }, window_b = { 0, 0 }, results_tab_a = { 0, 0 }, results_tab_b = { 0, 0 };
    Shown label = { 0, 0 }, ones_s = { 0, 0 }, tens_s = { 0, 0 }, rating = { 0, 0 };
    GameObject *a, *b, *ta, *tb, *text, *ones, *tens = 0;
    int rating_index = defeated < 15 ? defeated : 15;

    (void)opponent_index;
    WaitFrames(90.0f);
    PlaySound(SOUND_RESULTS);
    if (Endurance_ImpossibleRun()) {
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
            SPRITE_X(ta) = (int)(SCREEN_HEIGHT * 0.5f) - 6 + WIDE_SHIFT;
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

#define TITLE_CARD_PROCESS      0x7E01
#define TITLE_CARD_PRIORITY     32
#define TITLE_CARD_TIMEOUT      200
static volatile int title_card_state;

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

#define GREEN_BAR(side)         ((SavedObject *)((side) ? 0x0064E3F0 : 0x0064E3F8))
#define BAR_FLASH_LAYER         0x17
#define BAR_FLASH_PERIOD        15
#define BAR_FLASH_REPEATS       2
#define BAR_FLASH_PEAK          255.0f
#define IMAGE_CORNER_X(image, n)    (*(float *)((image) + 0x14 * (n)))
#define IMAGE_CORNER_Y(image, n)    (*(float *)((image) + 0x14 * (n) + 4))
#define IMAGE_CHANGED(image)        (*(int *)((image) + 0x50))

static Shown bar_white;
static int bar_flash_frame;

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
    for (corner = 0; corner < 4; corner++) {
        IMAGE_CORNER_X(SPRITE_IMAGE(white), corner) = IMAGE_CORNER_X(SPRITE_IMAGE(green), corner);
        IMAGE_CORNER_Y(SPRITE_IMAGE(white), corner) = IMAGE_CORNER_Y(SPRITE_IMAGE(green), corner);
    }
    IMAGE_CHANGED(SPRITE_IMAGE(white)) = 1;

    phase = bar_flash_frame % BAR_FLASH_PERIOD;
    if (phase < half)
        level = (float)phase / half;
    else
        level = 2.0f - (float)phase / half;
    SetSpriteAlpha(white, (int)(BAR_FLASH_PEAK * level));
    bar_flash_frame++;
}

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
        StartBarFlash();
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

static int NameSound(Fighter *fighter)
{
    char *info = fighter ? *(char **)((char *)fighter + 0xC80) : 0;
    return info ? *(int *)(info + 0x68) : 0;
}

#define NAME_LAYER              28
#define FRAME_LAYER             39

#define NAME_FADE_STEP          8

void Endurance_ShowName(Player *player, int wait_before, int hold)
{
    Shown text, frame_a, frame_b;
    GameObject *a, *b;
    int sound, alpha;

    WaitFrames((float)wait_before);
    sound = Restored_PickCall((char *)player, NameSound(player->fighter));
    if (sound)
        PlaySound(sound);
    Show(&text, CreateTextCentred(TEXT_ID, FONT_NAMES,
                                  Restored_NameOf((char *)player, CHARACTER_NAMES[player->character * CHARACTER_NAMES_STRIDE]),
                                  SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2 - 2, NAME_LAYER));
    b = ShowArt(&frame_b, "NAMEFRAME_B", FRAME_LAYER);
    a = ShowArt(&frame_a, "NAMEFRAME_A", FRAME_LAYER);
    if (a)
        SPRITE_Y(a) = (int)(SCREEN_HEIGHT / 2 - IMAGE_HEIGHT(SPRITE_IMAGE(a)) * 0.5f);
    if (a && b) {
        int x = (int)((SCREEN_WIDTH / 2 - 160.0f) + IMAGE_WIDTH(SPRITE_IMAGE(a)));
        SPRITE_X(b) = x;
        SPRITE_Y(b) = SPRITE_Y(a);
        SPRITE_X(a) = x - IMAGE_WIDTH(SPRITE_IMAGE(a));
    }
    WaitFrames((float)hold);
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

void Endurance_RemoveAllSkulls(void)
{
    RemoveSkulls(0);
    RemoveSkulls(1);
}

void Endurance_DrawSkulls(Player *player, int x, int y, int flipped)
{
    int side = player->side ? 1 : 0;
    int start_x = x, row = 0, in_row = 0, row_y = 0, i, n = player->round_wins;
    int flags = (flipped ? 0x04 : 0) | 0x10;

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

#define DrawSkullsNormally      ((void (*)(Player *player, int slot, int x, int y, int flipped))0x00198030)

void Endurance_SkullsHook(Player *player, int slot, int x, int y, int flipped)
{
    if (GetGameMode() == GAME_MODE_ENDURANCE)
        Endurance_DrawSkulls(player, x, y, flipped);
    else
        DrawSkullsNormally(player, slot, x, y, flipped);
}
