#include "game.h"
#include "shared.h"
#include "restored.h"

typedef struct {
    const ArchiveKey *file;
    int unused[2];
    ArchiveGroup groups[4];
    int end;
} CourtyardArchive;

extern CourtyardArchive Restored_CourtyardArchive;

static ArchiveKey court_file  = { "courtyard.ssf",       &Restored_CourtyardArchive, 4, 0 };
static ArchiveKey court_arena = { "courtyard.sec",       &Restored_CourtyardArchive, 1, 0 };
static ArchiveKey court_mko   = { "courtyard.mko",       &Restored_CourtyardArchive, 3, 0 };
static ArchiveKey court_fx    = { "courtyard_fx.mko",    &Restored_CourtyardArchive, 3, 0 };
static ArchiveKey court_anims = { "courtyard_anims.sec", &Restored_CourtyardArchive, 2, 0 };

CourtyardArchive Restored_CourtyardArchive __attribute__((section(".data"))) = {
    &court_file, { 0, 0 },
    {
        { &court_arena, 0, 0 },
        { &court_mko,   0, 0 },
        { &court_fx,    0, 0 },
        { &court_anims, 0, 0 },
    },
    0
};

const char Restored_CourtyardScript[] = "courtyard.mko";

extern CourtyardArchive Restored_KuatanArchive;

static ArchiveKey kuatan_file  = { "kuatanpalace.ssf",       &Restored_KuatanArchive, 4, 0 };
static ArchiveKey kuatan_arena = { "kuatanpalace.sec",       &Restored_KuatanArchive, 1, 0 };
static ArchiveKey kuatan_mko   = { "kuatanpalace.mko",       &Restored_KuatanArchive, 3, 0 };
static ArchiveKey kuatan_fx    = { "kuatanpalace_fx.mko",    &Restored_KuatanArchive, 3, 0 };
static ArchiveKey kuatan_anims = { "kuatanpalace_anims.sec", &Restored_KuatanArchive, 2, 0 };

CourtyardArchive Restored_KuatanArchive __attribute__((section(".data"))) = {
    &kuatan_file, { 0, 0 },
    {
        { &kuatan_arena, 0, 0 },
        { &kuatan_mko,   0, 0 },
        { &kuatan_fx,    0, 0 },
        { &kuatan_anims, 0, 0 },
    },
    0
};

const char Restored_KuatanScript[] = "kuatanpalace.mko";

const int Restored_GuardBones[] = { 17, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0 };

#define FLARES              8
#define FLARE_PROCESS       0x7E38
#define FLARE_PICTURE       0x7E40
#define FLARE_LAYER         12
#define STAGE_ART           0x20028
#define FLARE_ANGLE         0.6982f
#define SEEN_FROM           (*(char *volatile *)0x0069EAF4)
#define FindSprite          ((GameObject *(*)(int id))0x001732B0)
#define DirectionAngles     ((void (*)(float *angles, const float *direction))0x00156A10)
#define WrapAngles          ((void (*)(float *angles))0x00156840)

static const float sun[3] = { 105.993f, 79.428f, 259.765f };
static const struct { float along; const char *courtyard, *yinyang; } flares[FLARES] = {
    { -0.65f, "CY_FLARES3",  "YY_FLARES3"  }, { -0.5f,  "CY_FLARES2",  "YY_FLARES2"  },
    { -0.35f, "CY_FLARES1",  "YY_FLARES1"  }, { -0.08f, "CY_FLAREDOT", "YY_FLAREDOT" },
    { 0.19f,  "CY_FLAREDOT", "YY_FLAREDOT" }, { 0.5f,   "CY_FLARES5",  "YY_FLARES5"  },
    { 0.75f,  "CY_FLARES6",  "YY_FLARES6"  }, { 1.0f,   "CY_FLARES7",  "YY_FLARES7"  },
};

static float Size(float x)
{
    return x < 0.0f ? -x : x;
}

static int FindSun(float *across, float *down)
{
    char *camera = SEEN_FROM;
    float from[4], to[4], angles[4], there;
    int i;

    if (!camera)
        return 0;
    for (i = 0; i < 3; i++) {
        from[i] = *(float *)(camera + 0xC0 + 4 * i);
        to[i] = sun[i] - from[i];
    }
    DirectionAngles(angles, to);
    for (i = 0; i < 3; i++)
        angles[i] -= *(float *)(camera + 0xF0 + 4 * i);
    WrapAngles(angles);
    for (i = 0; i < 2; i++)
        if (angles[i] > 3.1415927f)
            angles[i] -= 6.2831855f;
    *down = angles[0] / FLARE_ANGLE;
    *across = angles[1] / FLARE_ANGLE;
    if (Size(*down) >= 1.0f || Size(*across) >= 1.0f)
        return 0;
    if (CURRENT_STAGE == STAGE_COURTYARD) {
        there = (22.25f - from[2]) / to[2];
        from[0] += to[0] * there;
        from[1] += to[1] * there;
        if (from[0] > -7.75f && from[0] < 8.16f && from[1] > 0.0f && from[1] < 9.55f)
            return 0;
    }
    return 1;
}

static void FlareProcess(void)
{
    static GameObject *pictures[FLARES];
    int i;

    for (i = 0; i < FLARES; i++) {
        pictures[i] = CreateSprite(STAGE_ART, FLARE_PICTURE + i, CURRENT_STAGE == STAGE_COURTYARD ? flares[i].courtyard
                                   : flares[i].yinyang, 0, FLARE_LAYER);
        if (pictures[i]) {
            *(int *)(SPRITE_IMAGE(pictures[i]) + 0x6C) = 5;
            *(int *)(SPRITE_IMAGE(pictures[i]) + 0x70) = 2;
        }
    }
    for (;;) {
        float across, down, far;
        int seen = FindSun(&across, &down);

        for (i = 0; i < FLARES; i++) {
            GameObject *o = pictures[i];

            if (!o)
                continue;
            SPRITE_SCALE_X(o) = SPRITE_SCALE_Y(o) = seen ? 1.0f : 0.0f;
            if (seen) {
                char *image = SPRITE_IMAGE(o);

                far = Size(across) > Size(down) ? Size(across) : Size(down);
                SPRITE_X(o) = (int)(SCREEN_WIDTH / 2 * (1.0f + across * flares[i].along) - IMAGE_WIDTH(image) / 2);
                SPRITE_Y(o) = (int)(SCREEN_HEIGHT / 2 * (1.0f + down * flares[i].along) - IMAGE_HEIGHT(image) / 2);
                SetSpriteAlpha(o, (int)(255.0f * (0.25f + 0.75f * (1.0f - far))));
            }
        }
        WaitFrames(1.0f);
    }
}

void Restored_FlareOff(void)
{
    int i;

    KillProcesses(FLARE_PROCESS);
    for (i = 0; i < FLARES; i++) {
        GameObject *old = FindSprite(FLARE_PICTURE + i);

        if (old)
            DestroyObject(old);
    }
}

void Restored_Flare(void)
{
    Restored_FlareOff();
    CreateProcess(FLARE_PROCESS, 0x1F, FlareProcess, 0, 0);
}
