#include "game.h"
#include "restored.h"
#include "language.h"
#include "settings.h"

#define LANGUAGE                (*(volatile int *)0x0064E29C)
#define OPTIONS_CHANGED         (*(volatile int *)0x0064EB88)
#define DISC_LANGUAGES          PORTUGUESE
#define PERMANENT_STRINGS       ((const ArchiveKey *)0x005B4778)
#define CompareNames            ((int (*)(const char *, const char *))0x001DEB10)
#define CompareWords            ((int (*)(const char *, const char *))0x001DE7B0)

#define PORTUGUESE_GROUPS       207

typedef struct {
    int *entry;
    int offset, size;
} OtherGroup;

OtherGroup Portuguese_Groups[PORTUGUESE_GROUPS] __attribute__((used, section(".data"))) = { { 0, 0, 0 } };

#define ONLINE_TERMS            ((int *)0x00610D50)

int Online_Terms[DISC_LANGUAGES][2] __attribute__((used, section(".data"))) = { { 0, 0 } };

int Language_Texts;
static int swapped;

typedef struct {
    const void *file;
    int unused[2];
    ArchiveGroup groups[1];
} Archive;

static const ArchiveGroup *Find(const char *name)
{
    const ArchiveGroup *group = ((const Archive *)SELECTED_ARCHIVE)->groups;

    for (; group->key; group++)
        if (!CompareNames(group->key->name, name))
            return group;
    return 0;
}

const ArchiveKey *Language_FindEnglish(const char *name)
{
    const ArchiveGroup *group = Find(name);
    return group ? group->key : 0;
}

static int IsTranslation(const char *english, const char *name, int language)
{
    static const char endings[DISC_LANGUAGES][5] = { "_eng", "_spa", "_ger", "_fre", "_ita" };
    int i;

    while (*english && *english != '.' && *english == *name)
        english++, name++;
    if (*english == 'e')
        english--, name--;
    if (*english == '_')
        for (i = 0; i < 4; i++)
            if (*english++ != endings[0][i])
                return 0;
    if (*english != '.')
        return 0;
    for (i = 0; i < 4; i++)
        if (*name++ != endings[language][i])
            return 0;
    return SameText(english, name);
}

static const ArchiveKey *Translated(const ArchiveGroup *group, int language)
{
    int i;

    if (language <= 0 || language >= DISC_LANGUAGES || group->key == PERMANENT_STRINGS)
        return group->key;
    for (i = 1; i <= language; i++)
        if (!group[i].key)
            return group->key;
    return IsTranslation(group->key->name, group[language].key->name, language) ? group[language].key : group->key;
}

const ArchiveKey *Language_FindGroup(const char *name)
{
    const ArchiveGroup *group = Find(name);
    return group ? Translated(group, LANGUAGE) : 0;
}

const ArchiveKey *Language_Step(const ArchiveKey *key, int language)
{
    const ArchiveGroup *group = ((const Archive *)SELECTED_ARCHIVE)->groups;

    for (; group->key; group++)
        if (group->key == key)
            return Translated(group, language);
    return key;
}

int Language_SkipWords(const char *language, const char *wanted)
{
    return CompareWords(language, wanted) && CompareWords(language, "English-US");
}

int Language_Picked(void)
{
    return Settings_Language();
}

void Language_Pick(int language)
{
    if (language < 0 || language > PORTUGUESE || language == Settings_Language())
        return;
    Settings_KeepLanguage(language);
    OPTIONS_CHANGED = 1;
}

static void SwapGroups(void)
{
    OtherGroup *group;

    for (group = Portuguese_Groups; group < Portuguese_Groups + PORTUGUESE_GROUPS; group++) {
        int offset = group->entry[0], size = group->entry[1];
        group->entry[0] = group->offset;
        group->entry[1] = group->size;
        group->offset = offset;
        group->size = size;
    }
}

int Language_Switch(void)
{
    int language = Settings_Language();

    Language_Texts = language;
    LANGUAGE = language == PORTUGUESE ? 0 : language;
    if (swapped != (language == PORTUGUESE)) {
        swapped ^= 1;
        SwapGroups();
    }
    ONLINE_TERMS[0] = Online_Terms[LANGUAGE][0];
    ONLINE_TERMS[1] = Online_Terms[LANGUAGE][1];
    return language != 0;
}
