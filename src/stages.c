/*
 * The two Monolith arenas (MONOLITH OF DELIA and MONOLITH OF ARGUS) back in
 * stage select.
 *
 * Both are already full stages in the game: entries 29 and 35 of the stage
 * table, with their own scripts, names and loading screens. Konquest fights in
 * them, but stage select never offered them. Two things kept them out:
 *
 *  1. Stage select's list (0x005A2A20) has 34 stages and they aren't in it.
 *     The list here is the same one with the two added, and the exe patch
 *     points the game at it.
 *
 *  2. Their scripts ask for the arena from the Konquest level itself
 *     (obelisk_01.sec / obelisk_02.sec). In Konquest that group is already
 *     loaded. Anywhere else the loader looks for it in the stage's own file,
 *     doesn't find it, and the fight has no arena. Restored_LoadStageGroup
 *     loads it from the level's file instead.
 */

#include "restored.h"

typedef struct {
    int stage;              /* stage number */
    const char *preview;    /* picture in pselart.ssf */
    int icons;              /* bits 1, 2, 4: read by 0x00188E50, 0x00188E10, 0x00188DD0 */
} StageSelectEntry;

#define GAME_STRING(address)    ((const char *)(address))

/* Stage select's list, in the game's order, with the Monoliths after the
   stages before them in the stage table. Must match STAGE_SELECT_COUNT in
   the exe patch. */
const StageSelectEntry Restored_StageSelectList[] = {
    {  2, GAME_STRING(0x005FC058), 5 },     /* BGS_ARMORY */
    {  6, GAME_STRING(0x005FC070), 5 },     /* BGS_BATTLEARENA */
    {  3, GAME_STRING(0x005FC080), 3 },     /* BGS_BELLTOWER */
    { 19, GAME_STRING(0x005FC090), 3 },     /* BGS_EVILTOWER */
    { 13, GAME_STRING(0x005FC0A0), 1 },     /* BGS_FALLINGCLIFF */
    { 17, GAME_STRING(0x005FC0B8), 7 },     /* BGS_FIREWELL */
    {  5, GAME_STRING(0x005FC0C8), 2 },     /* BGS_GOROS_LAIR */
    {  9, GAME_STRING(0x005FC0D8), 2 },     /* BGS_HELL */
    { 14, GAME_STRING(0x005FC0F0), 3 },     /* BGS_HELLSFOUNDRY */
    { 10, GAME_STRING(0x005FC108), 1 },     /* BGS_LUMBERMILL */
    { 11, GAME_STRING(0x005FC118), 0 },     /* BGS_PYRAMIDTOP */
    { 16, GAME_STRING(0x005FC130), 2 },     /* BGS_METEORSTORM */
    { 15, GAME_STRING(0x005FC140), 2 },     /* BGS_NETHERBELLY */
    {  1, GAME_STRING(0x005FC150), 2 },     /* BGS_PRISON */
    {  8, GAME_STRING(0x005FC160), 2 },     /* BGS_REPTILESLAIR */
    { 12, GAME_STRING(0x005FC178), 3 },     /* BGS_SKYTEMPLE */
    { 18, GAME_STRING(0x005FC190), 0 },     /* BGS_SOULCHAMBER */
    {  0, GAME_STRING(0x005FC1A0), 1 },     /* BGS_SUBWAY */
    {  7, GAME_STRING(0x005FC1B0), 3 },     /* BGS_WASTELANDS */
    { 20, GAME_STRING(0x005FC1C0), 3 },     /* BGS_OUTWORLDSPIRE */
    { STAGE_NEXUS, "BGS_NEXUS", 0 },        /* Deception's picture */
    { STAGE_PIT, "BGS_THEPIT", 0 },         /* Deception's picture too */
    { 26, GAME_STRING(0x005FC1E0), 0 },     /* BGS_KON_JUNGLE4_ARENA */
    { 27, GAME_STRING(0x005FC200), 0 },     /* BGS_KON_ICEPATH_ARENA */
    { 28, GAME_STRING(0x005FC220), 0 },     /* BGS_KON_ICEPALACE_ARENA */
    { STAGE_MONOLITH_OF_DELIA, "BGS_KON_OBELISK_02", 0 },
    { 30, GAME_STRING(0x005FC240), 0 },     /* BGS_KON_FIREMOUNTAIN_ARENA */
    { 31, GAME_STRING(0x005FC260), 0 },     /* BGS_KON_INNERSPIRE_ARENA1 */
    { 32, GAME_STRING(0x005FC280), 0 },     /* BGS_KON_THRONEROOM */
    { 33, GAME_STRING(0x005FC2A0), 0 },     /* BGS_KON_MAPROOM */
    { 34, GAME_STRING(0x005FC2B0), 0 },     /* BGS_KON_SK_THRONEROOM */
    { STAGE_MONOLITH_OF_ARGUS, "BGS_KON_OBELISK_01", 0 },
    { 37, GAME_STRING(0x005FC2D0), 0 },     /* BGS_KON_SK_BALCONY */
    { 38, GAME_STRING(0x005FC2F0), 0 },     /* BGS_KON_SCORPION_LAIR */
    { 39, GAME_STRING(0x005FC310), 0 },     /* BGS_KON_FINAL_BATTLE */
    { 40, GAME_STRING(0x005FC328), 0 },     /* BGS_KON_FOREST */
    { 41, GAME_STRING(0x005FC340), 0 },     /* BGS_KON_CAVE_ARENA */
    { 42, GAME_STRING(0x005FC360), 0 },     /* BGS_KON_RED_CAVE_ARENA */
};

/*
 * Replaces IsStageLocked (0x00141770, patched to jump here). Same rules as the
 * game's, except the Monoliths, Nexus and the Pit are always open: nothing in the game
 * ever unlocks them, since they were never meant for stage select.
 */
int Restored_IsStageLocked(int stage)
{
    if (stage < 0 || stage >= STAGE_COUNT)
        return 1;
    if (stage == STAGE_MONOLITH_OF_DELIA || stage == STAGE_MONOLITH_OF_ARGUS || stage == STAGE_NEXUS ||
        stage == STAGE_PIT)
        return 0;

    /* bit 0 set and bit 1 clear: everything unlocked */
    if ((STAGE_SETTINGS & 1) && !(STAGE_SETTINGS & 2))
        return 0;

    return ((STAGES_UNLOCKED_SAVED | STAGES_UNLOCKED_GAME) & (1ULL << stage)) == 0;
}

/* Arena groups a stage script asks for that live in another file. */
typedef struct {
    const char *group;
    void *archive;
} BorrowedGroup;

static const BorrowedGroup borrowed_groups[] = {
    { "obelisk_01.sec", OBELISK_01_ARCHIVE },
    { "obelisk_02.sec", OBELISK_02_ARCHIVE },
};

static int same_name(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/*
 * Called by the stage loader (0x00151FC0) to load the stage's arena group.
 * Anything the stage's own file has loads the normal way. Only when it isn't
 * there (which used to mean no arena at all) is it looked for in the borrowed
 * list. Then it's loaded from that file, and the stage's file is selected
 * again.
 */
int Restored_LoadStageGroup(int pool, const char *group, int wait)
{
    unsigned int i;

    if (FindGroupInArchive(group))
        return LoadGroupByName(pool, group, wait);

    for (i = 0; i < sizeof(borrowed_groups) / sizeof(borrowed_groups[0]); i++) {
        if (same_name(group, borrowed_groups[i].group)) {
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
