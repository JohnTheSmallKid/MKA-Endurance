#include "game.h"
#include "version.h"

#define VERSION_FONT    0
#define VERSION_LAYER   1
#define VERSION_BOTTOM  30
#define VERSION_STEP    22
#define VERSION_MARGIN  40
#define TEXT_FLAGS(text) (((unsigned char *)(text))[0xC])

GameObject *Version_Show(void)
{
    int right = SCREEN_WIDTH - VERSION_MARGIN;
    GameObject *name = CreateTextRight(0, VERSION_FONT, MOD_VERSION, right, VERSION_BOTTOM + VERSION_STEP, VERSION_LAYER);

    if (name)
        TEXT_FLAGS(name) |= 2;
    return CreateTextRight(0, VERSION_FONT, MOD_RELEASED, right, VERSION_BOTTOM, VERSION_LAYER);
}
