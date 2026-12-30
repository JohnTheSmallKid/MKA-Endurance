#include "restored.h"

typedef struct {
    int stage;
    const char *preview;
    int icons;
} StageSelectEntry;

#define GAME_STRING(address)    ((const char *)(address))

const StageSelectEntry Restored_StageSelectList[] = {
    {  2, GAME_STRING(0x005FC058), 5 },
    {  6, GAME_STRING(0x005FC070), 5 },
    {  3, GAME_STRING(0x005FC080), 2 },
    { 19, GAME_STRING(0x005FC090), 3 },
    { 13, GAME_STRING(0x005FC0A0), 1 },
    { 17, GAME_STRING(0x005FC0B8), 7 },
    {  5, GAME_STRING(0x005FC0C8), 2 },
    {  9, GAME_STRING(0x005FC0D8), 2 },
    { 14, GAME_STRING(0x005FC0F0), 3 },
    { 10, GAME_STRING(0x005FC108), 1 },
    { 11, GAME_STRING(0x005FC118), 0 },
    { 16, GAME_STRING(0x005FC130), 2 },
    { 15, GAME_STRING(0x005FC140), 2 },
    {  1, GAME_STRING(0x005FC150), 2 },
    {  8, GAME_STRING(0x005FC160), 2 },
    { 12, GAME_STRING(0x005FC178), 3 },
    { 18, GAME_STRING(0x005FC190), 0 },
    {  0, GAME_STRING(0x005FC1A0), 1 },
    {  7, GAME_STRING(0x005FC1B0), 3 },
    { 20, GAME_STRING(0x005FC1C0), 3 },
    { STAGE_NEXUS, "BGS_NEXUS", 1 },
    { STAGE_PIT, "BGS_THEPIT", 1 },
    { STAGE_COURTYARD, "BGS_COURTYARD", 0 },
    { STAGE_KUATAN, "BGS_KUATAN", 1 },
    { STAGE_WU_SHI, "BGS_WUSHI", 0 },
    { STAGE_LAVA_SHRINE, "BGS_LAVASHRINE", 0 },
    { STAGE_MOLOCH_LAIR, "BGS_MOLOCHLAIR", 0 },
    { STAGE_LOST_TOMB, "BGS_LOSTTOMB", 0 },
    { STAGE_LIVING_FOREST, "BGS_LIVINGFOREST", 0 },
    { STAGE_PORTAL, "BGS_PORTAL", 0 },
    { STAGE_FORTRESS, "BGS_FORTRESS", 1 },
    { STAGE_DEAD_POOL, "BGS_DEADPOOL", 1 },
    { STAGE_YIN_YANG, "BGS_YINYANG", 1 },
    { 26, GAME_STRING(0x005FC1E0), 0 },
    { 27, GAME_STRING(0x005FC200), 0 },
    { 28, GAME_STRING(0x005FC220), 0 },
    { STAGE_FROST_ROOM, "BGS_FROSTROOM", 0 },
    { STAGE_SPIKE_ROOM, "BGS_SPIKEROOM", 1 },
    { STAGE_MONOLITH_OF_DELIA, "BGS_KON_OBELISK_02", 0 },
    { 30, GAME_STRING(0x005FC240), 0 },
    { 31, GAME_STRING(0x005FC260), 0 },
    { 32, GAME_STRING(0x005FC280), 0 },
    { 33, GAME_STRING(0x005FC2A0), 0 },
    { 34, GAME_STRING(0x005FC2B0), 0 },
    { STAGE_MONOLITH_OF_ARGUS, "BGS_KON_OBELISK_01", 0 },
    { 37, GAME_STRING(0x005FC2D0), 0 },
    { 38, GAME_STRING(0x005FC2F0), 0 },
    { 39, GAME_STRING(0x005FC310), 0 },
    { 40, GAME_STRING(0x005FC328), 0 },
    { 41, GAME_STRING(0x005FC340), 0 },
    { 42, GAME_STRING(0x005FC360), 0 },
};

unsigned int Restored_StageTable[STAGE_COUNT][STAGE_ENTRY_WORDS] __attribute__((section(".data"))) = { { 0 } };

int Restored_IsStageLocked(int stage)
{
    if (stage < 0 || stage >= STAGE_COUNT)
        return 1;
    if (stage == STAGE_MONOLITH_OF_DELIA || stage == STAGE_MONOLITH_OF_ARGUS || stage == STAGE_NEXUS ||
        stage == STAGE_PIT || stage == STAGE_FROST_ROOM || stage > STAGE_RANDOM)
        return 0;

    if ((STAGE_SETTINGS & 1) && !(STAGE_SETTINGS & 2))
        return 0;

    return ((STAGES_UNLOCKED_SAVED | STAGES_UNLOCKED_GAME) & (1ULL << stage)) == 0;
}

typedef struct {
    const char *group;
    void *archive;
} BorrowedGroup;

static const BorrowedGroup borrowed_groups[] = {
    { "obelisk_01.sec", OBELISK_01_ARCHIVE },
    { "obelisk_02.sec", OBELISK_02_ARCHIVE },
};

int Restored_LoadStageGroup(int pool, const char *group, int wait)
{
    unsigned int i;

    if (FindGroupInArchive(group))
        return LoadGroupByName(pool, group, wait);

    for (i = 0; i < sizeof(borrowed_groups) / sizeof(borrowed_groups[0]); i++) {
        if (SameText(group, borrowed_groups[i].group)) {
            void *stage_archive = SELECTED_ARCHIVE;
            int result;

            SelectArchive(borrowed_groups[i].archive);
            result = LoadGroupByName(pool, group, wait);
            FinishLoading(pool);
            SelectArchive(stage_archive);
            return result;
        }
    }
    return LoadGroupByName(pool, group, wait);
}
