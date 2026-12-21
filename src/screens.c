/*
 * Loading screens for the restored stages.
 *
 * A stage's loading scene is "<folder>/<screen>" (stage table, 4th word): the
 * scene loader (0x002F7F80) makes "scr_<folder>.sec" and looks it up in
 * screen_engine.ssf's table of contents (0x0061D630) with 0x0026EC40.
 *
 *  - NEXUS ARENA "nexus/nexus" and THE PIT "pit/pit". scr_nexus.sec
 *    and scr_pit.sec get added at the end of screen_engine.ssf. The
 *    exe's table has no room for them, so the lookup (0x002F7FC8,
 *    Endurance_FindScreenGroup) ends up in Restored_FindScreenGroup, which
 *    knows them: their keys point at Restored_ScreenArchive, a table with
 *    just those two (offsets and sizes filled in by the exe patch from
 *    the built file). Their load requests (0x002F7FE4) go through
 *    Restored_RequestScreenGroup.
 *
 *  - MONOLITH OF DELIA: the game's path is "kqoblst1/kq_obelisk2", but the
 *    kq_obelisk2 screen (the red room) is in scr_kqoblst2.sec, not
 *    scr_kqoblst1.sec, so the stage never had a loading screen.
 */

#include "restored.h"

typedef struct ScreenKey {
    const char *name;
    const void *archive;
    int kind;                   /* 1: art */
    int unused;
} ScreenKey;

typedef struct {
    const ScreenKey *key;
    unsigned int offset;
    unsigned int size;
} ScreenGroup;

typedef struct {
    const void *file;           /* screen_engine.ssf's file key */
    int unused[2];
    ScreenGroup groups[2];
    int end;
} ScreenArchive;

#define SCREEN_ENGINE_FILE_KEY  ((const void *)0x005B94B8)

extern ScreenArchive Restored_ScreenArchive;

static const ScreenKey nexus_key = { "scr_nexus.sec", &Restored_ScreenArchive, 1, 0 };
static const ScreenKey pit_key = { "scr_pit.sec", &Restored_ScreenArchive, 1, 0 };

/* offsets and sizes written by the exe patch, in this order */
ScreenArchive Restored_ScreenArchive __attribute__((aligned(16))) = {
    SCREEN_ENGINE_FILE_KEY, { 0, 0 },
    { { &nexus_key, 0, 0 }, { &pit_key, 0, 0 } },
    0
};

const char Restored_NexusLoadingScreen[] = "nexus/nexus";
const char Restored_PitLoadingScreen[] = "pit/pit";
const char Restored_DeliaLoadingScreen[] = "kqoblst2/kq_obelisk2";

/* "scr_<scene>.sec", or a language's "scr_<scene>_<lang>.sec": all get the one scene */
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

/* the scene loader's lookup (0x002F7FC8: jal 0x0026EC40) goes to
 * Endurance_FindScreenGroup first, which ends up here for anything it
 * doesn't know */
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

/*
 * replaces the scene loader's load request (0x002F7FE4: jal 0x0019B890).
 * A request remembers the archive selected when it's made (0x003DE210 reads
 * it with 0x0026F060), and the read looks the group up there. The loader has
 * screen_engine.ssf's own table selected, which doesn't have our scenes,
 * so for those Restored_ScreenArchive gets selected while the request is made.
 */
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

/*
 * Khameleon's loading picture: load_khameleon.sec, a group
 * added at the end of pselart.ssf. Its entry is
 * in Endurance_LoadScreenToc (endurance_loading.c), the copy of pselart.ssf's
 * table the fight loader uses.
 */
const char Restored_KhameleonLoading[] = "load_khameleon.sec";
