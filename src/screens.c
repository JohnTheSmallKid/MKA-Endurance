#include "restored.h"

typedef struct {
    const void *file;
    int unused[2];
    ArchiveGroup groups[2];
    int end;
} ScreenArchive;

#define SCREEN_ENGINE_FILE_KEY  ((const void *)0x005B94B8)

extern ScreenArchive Restored_ScreenArchive;

static const ArchiveKey nexus_key = { "scr_nexus.sec", &Restored_ScreenArchive, 1, 0 };
static const ArchiveKey pit_key = { "scr_pit.sec", &Restored_ScreenArchive, 1, 0 };

ScreenArchive Restored_ScreenArchive __attribute__((aligned(16))) = {
    SCREEN_ENGINE_FILE_KEY, { 0, 0 },
    { { &nexus_key, 0, 0 }, { &pit_key, 0, 0 } },
    0
};

const char Restored_NexusLoadingScreen[] = "nexus/nexus";
const char Restored_PitLoadingScreen[] = "pit/pit";
const char Restored_DeliaLoadingScreen[] = "kqoblst2/kq_obelisk2";

static int IsScene(const char *name, const char *prefix)
{
    while (*prefix && *name == *prefix)
        name++, prefix++;
    if (*prefix)
        return 0;
    if (*name == '_')
        while (*name && *name != '.')
            name++;
    return name[0] == '.' && name[1] == 's' && name[2] == 'e' && name[3] == 'c' && name[4] == 0;
}

const void *Restored_FindScreenGroup(const char *name)
{
    const void *key = FindGroupInArchive(name);

    if (key)
        return key;
    if (IsScene(name, "scr_nexus"))
        return &nexus_key;
    if (IsScene(name, "scr_pit"))
        return &pit_key;
    return 0;
}

#define RequestGroup(pool, key, flag) \
    ((int (*)(int, const void *, int))0x0019B890)(pool, key, flag)

int Restored_RequestScreenGroup(int pool, const void *key, int flag)
{
    void *selected;
    int result;

    if (key != &nexus_key && key != &pit_key)
        return RequestGroup(pool, key, flag);
    selected = SELECTED_ARCHIVE;
    SelectArchive(&Restored_ScreenArchive);
    result = RequestGroup(pool, key, flag);
    SelectArchive(selected);
    return result;
}

const char Restored_KhameleonLoading[] = "load_khameleon.sec";
