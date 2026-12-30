#include "restored.h"

#define SCENES  13

typedef struct {
    const void *file;
    int unused[2];
    ArchiveGroup groups[SCENES];
    int end;
} ScreenArchive;

#define SCREEN_ENGINE_FILE_KEY  ((const void *)0x005B94B8)

extern ScreenArchive Restored_ScreenArchive;

static const ArchiveKey scene_keys[SCENES] = {
    { "scr_nexus.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_pit.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_court.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_kuatan.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_wushi.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_shrine.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_moloch.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_forest.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_portal.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_fortre.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_deadpl.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_losttm.sec", &Restored_ScreenArchive, 1, 0 },
    { "scr_yinyan.sec", &Restored_ScreenArchive, 1, 0 },
};

ScreenArchive Restored_ScreenArchive __attribute__((aligned(16))) = {
    SCREEN_ENGINE_FILE_KEY, { 0, 0 },
    { { &scene_keys[0], 0, 0 }, { &scene_keys[1], 0, 0 }, { &scene_keys[2], 0, 0 },
      { &scene_keys[3], 0, 0 }, { &scene_keys[4], 0, 0 }, { &scene_keys[5], 0, 0 },
      { &scene_keys[6], 0, 0 }, { &scene_keys[7], 0, 0 }, { &scene_keys[8], 0, 0 },
      { &scene_keys[9], 0, 0 }, { &scene_keys[10], 0, 0 }, { &scene_keys[11], 0, 0 },
      { &scene_keys[12], 0, 0 } },
    0
};

const char Restored_NexusLoadingScreen[] = "nexus/nexus";
const char Restored_PitLoadingScreen[] = "pit/pit";
const char Restored_CourtyardLoadingScreen[] = "court/court";
const char Restored_KuatanLoadingScreen[] = "kuatan/kuatan";
const char Restored_WuShiLoadingScreen[] = "wushi/wushi";
const char Restored_LavaShrineLoadingScreen[] = "shrine/shrine";
const char Restored_MolochLairLoadingScreen[] = "moloch/moloch";
const char Restored_LivingForestLoadingScreen[] = "forest/forest";
const char Restored_PortalLoadingScreen[] = "portal/portal";
const char Restored_FortressLoadingScreen[] = "fortre/fortre";
const char Restored_DeadPoolLoadingScreen[] = "deadpl/deadpl";
const char Restored_LostTombLoadingScreen[] = "losttm/losttm";
const char Restored_YinYangLoadingScreen[] = "yinyan/yinyan";
const char Restored_DeliaLoadingScreen[] = "kqoblst2/kq_obelisk2";

static int IsScene(const char *name, const char *scene)
{
    while (*scene != '.' && *name == *scene)
        name++, scene++;
    if (*scene != '.')
        return 0;
    if (*name == '_')
        while (*name && *name != '.')
            name++;
    return name[0] == '.' && name[1] == 's' && name[2] == 'e' && name[3] == 'c' && name[4] == 0;
}

const void *Restored_FindScreenGroup(const char *name)
{
    const void *key = FindGroupInArchive(name);
    int i;

    if (key)
        return key;
    for (i = 0; i < SCENES; i++)
        if (IsScene(name, scene_keys[i].name))
            return &scene_keys[i];
    return 0;
}

#define RequestGroup(pool, key, flag) \
    ((int (*)(int, const void *, int))0x0019B890)(pool, key, flag)

int Restored_RequestScreenGroup(int pool, const void *key, int flag)
{
    void *selected;
    int result;

    if ((const ArchiveKey *)key < scene_keys || (const ArchiveKey *)key >= scene_keys + SCENES)
        return RequestGroup(pool, key, flag);
    selected = SELECTED_ARCHIVE;
    SelectArchive(&Restored_ScreenArchive);
    result = RequestGroup(pool, key, flag);
    SelectArchive(selected);
    return result;
}

const char Restored_KhameleonLoading[] = "load_khameleon.sec";
