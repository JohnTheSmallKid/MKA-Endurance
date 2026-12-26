#include "restored.h"

#define StartEnding             ((void (*)(void *player))0x0052C3F0)
#define FOOTPRINT_PROCESS       0x5018

void Endurance_RemoveAllSkulls(void);

void Restored_StartEnding(void *player)
{
    KillProcesses(FOOTPRINT_PROCESS);
    Endurance_RemoveAllSkulls();
    StartEnding(player);
}
