/*
 * Blood footprints in the arcade ending.
 *
 * Stepping in a blood puddle starts a footprint process on that fighter
 * (0x00277180, process id 0x5018). It sticks to the fighter and stamps a
 * print every time the foot moves, and nothing ends it. The ending
 * (0x0052C3F0, started from 0x00169600 and 0x00169718) keeps the same
 * fighter, so whoever walked through blood in the last fight leaves prints
 * all over the ending. Clear them before it starts.
 *
 * Endurance's skulls under the life bar are its own sprites (see
 * endurance_banners.c), so they'd stay over the ending after beating Blaze.
 * Those go too.
 */

#include "restored.h"

#define StartEnding             ((void (*)(void *player))0x0052C3F0)
#define KillProcesses           ((void (*)(int id))0x0012EDC0)
#define FOOTPRINT_PROCESS       0x5018

void Endurance_RemoveAllSkulls(void);      /* endurance.h */

void Restored_StartEnding(void *player)
{
    KillProcesses(FOOTPRINT_PROCESS);
    Endurance_RemoveAllSkulls();
    StartEnding(player);
}
