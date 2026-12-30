#include "game.h"
#include "restored.h"
#include "shared.h"

#define SCRIPT_FLOATS   (*(float **)0x0064E808)
#define BODY(n)         (*(GameObject *volatile *)((n) ? 0x006601A8 : 0x00660160))

#define POSITION(object)        ((float *)((char *)(object) + 0xC0))
#define SPEED(object)           ((float *)((char *)(object) + 0xD0))
#define ANGLES(object)          ((float *)((char *)(object) + 0xF0))
#define FLAGS(object)           (*(int *)((char *)(object) + 0x0C))
#define HAS_POSITION            0x2
#define HAS_SPEED               0x4
#define HAS_ANGLES              0x10
#define HIDDEN                  0x40000
#define BONE_TURN               32
#define MATRIX(object)          (*(float **)((char *)(object) + 0x28))
#define FORWARD                 8

#define FindAnimation           ((void *(*)(int number))0x0023FFA0)
#define SetUpBones              ((void (*)(GameObject *object, const int *bones))0x0015F0A0)
#define ArcTangent2(y, x)       ((float (*)(float, float))0x0026DF10)(y, x)
extern void *Game_AnimateObject(GameObject *object, void *animation, const int *bones, int a, int b, int loop,
                                float speed);

void Restored_AnimateObject(void)
{
    int *args = SCRIPT_ARGS;
    void *animation = args[1] ? FindAnimation(args[2]) : 0;

    SCRIPT_RESULT[11] = animation ? (int)Game_AnimateObject((GameObject *)args[1], animation, (const int *)args[3],
                                                            args[4], args[5], args[7], SCRIPT_FLOATS[6]) : 0;
}

void Restored_SetUpBones(void)
{
    int *args = SCRIPT_ARGS;

    if (!args[1])
        return;
    if (args[2])
        SetUpBones((GameObject *)args[1], (const int *)args[2]);
    *(int *)(args[1] + 0x9C) = args[3];
    *(int *)(args[1] + 0x78) = args[4];
}

typedef struct {
    GameObject *model[2];
    char *animation;
} Fish;

#define FISH_COUNT              10
#define ANIMATION_OBJECT(a)     (*(SavedObject *)((a) + 0x10))
#define ANIMATION_FLAGS(a)      (*(int *)((a) + 0x38))
#define ANIMATION_FROM(a)       (*(float *)((a) + 0x3C))
#define ANIMATION_FRAME(a)      (*(float *)((a) + 0x40))

static void ShowFish(int side)
{
    Fish *fish = (Fish *)SCRIPT_ARGS[1];
    int i;

    for (i = 0; i < SCRIPT_ARGS[3] && i < FISH_COUNT; i++, fish++) {
        GameObject *model = fish->model[side];

        if (!model)
            continue;
        if (SCRIPT_ARGS[2]) {
            FLAGS(model) |= HIDDEN;
        } else {
            FLAGS(model) &= ~HIDDEN;
            if (fish->animation) {
                ANIMATION_OBJECT(fish->animation).object = model;
                ANIMATION_OBJECT(fish->animation).id = model->id;
            }
        }
    }
}

void Restored_ShowGoodFish(void)
{
    ShowFish(0);
}

void Restored_ShowEvilFish(void)
{
    ShowFish(1);
}

static float Spread(float most)
{
    return most * ((float)Random(2001) * 0.001f - 1.0f);
}

static void Face(GameObject *object, float x, float y, float z)
{
    ANGLES(object)[0] = -ArcTangent2(y, __builtin_sqrtf(x * x + z * z));
    ANGLES(object)[1] = ArcTangent2(x, z);
    ANGLES(object)[2] = 0.0f;
    FLAGS(object) |= HAS_ANGLES;
}

#define FrameMatrix             ((const float *(*)(void *frame))0x001A7580)

#define FISH_HEIGHT             -1.25f
#define FISH_TURN               2.2f

void Restored_StartFish(void)
{
    Fish *fish = (Fish *)SCRIPT_ARGS[1];
    GameObject *body = BODY(0);
    float away = 29.0f + Spread(2.0f), along, across, x, z, length;
    const float *camera;
    int i, side;

    if (!body || !FIGHT_CAMERA)
        return;
    camera = FrameMatrix(*(void **)(FIGHT_CAMERA + 4));
    x = camera[FORWARD];
    z = camera[FORWARD + 2];
    length = __builtin_sqrtf(x * x + z * z);
    if (length < 0.01f)
        return;
    x /= length;
    z /= length;
    along = POSITION(body)[0] * x + POSITION(body)[2] * z;
    across = along * along + away * away - POSITION(body)[0] * POSITION(body)[0] - POSITION(body)[2] * POSITION(body)[2];
    if (across < 0.0f)
        return;
    across = __builtin_sqrtf(across) - along;
    x = POSITION(body)[0] + x * across;
    z = POSITION(body)[2] + z * across;
    for (i = 0; i < SCRIPT_ARGS[2] && i < FISH_COUNT; i++, fish++) {
        for (side = 0; side < 2; side++) {
            GameObject *model = fish->model[side];

            if (!model)
                continue;
            POSITION(model)[0] = x;
            POSITION(model)[1] = FISH_HEIGHT;
            POSITION(model)[2] = z;
            ANGLES(model)[0] = ANGLES(model)[2] = 0.0f;
            ANGLES(model)[1] = ArcTangent2(-x, -z) + FISH_TURN;
            FLAGS(model) = (FLAGS(model) & ~HAS_SPEED) | HAS_ANGLES | HAS_POSITION;
        }
        if (fish->animation) {
            ANIMATION_FROM(fish->animation) = ANIMATION_FRAME(fish->animation) = 0.0f;
            ANIMATION_FLAGS(fish->animation) |= 3;
        }
    }
}

enum { SWIM_IN, SWIM_BACK, LAST_BITE, DIVE, SWIM_OFF, GONE };

#define PIRANHA_PROCESS         0x7E32
#define PIRANHA_PRIORITY        32
#define SURFACE                 -0.15f
#define WAVE                    0.07f
#define SPLASH_SOUND            ((292 << 16) | 0xFF22)
#define BITE_SOUND              ((292 << 16) | 0xFF20)
#define PlayerVoice             ((int (*)(int voices, int voice))0x0012CB50)
#define VOICES_OF(n)            (*(int *)((n) ? 0x006601A4 : 0x0066015C))

static const struct {
    unsigned char bone, start;
    unsigned short frames;
} hunts[FISH_COUNT] = {
    { 25, 1, 220 }, { 24, 4, 226 }, { 8, 7, 224 }, { 7, 10, 232 }, { 21, 3, 246 },
    { 20, 6, 256 }, { 4, 11, 251 }, { 5, 8, 266 }, { 2, 9, 279 }, { 1, 12, 248 }
};

static struct {
    SavedObject model;
    int state, count, left, turn, turns, way;
} piranhas[FISH_COUNT];
static SavedObject eaten;

static void HeadFor(GameObject *fish, float *bone, int frames)
{
    int i;

    for (i = 0; i < 3; i++)
        SPEED(fish)[i] = (bone[i] - POSITION(fish)[i]) / (float)frames;
}

static void MovePiranha(int n, GameObject *body)
{
    static Vector3 middle;
    GameObject *fish = StillValid(&piranhas[n].model);
    float bone[4], *speed;
    int i;

    if (!fish || piranhas[n].state == GONE)
        return;
    speed = SPEED(fish);
    BonePosition(body, hunts[n].bone, &middle, (Vector3 *)bone);
    piranhas[n].left--;
    if (--piranhas[n].count < 0) {
        if (piranhas[n].left < 15 && piranhas[n].state < LAST_BITE) {
            piranhas[n].state = LAST_BITE;
            piranhas[n].count = 10;
            HeadFor(fish, bone, 10);
        } else if (piranhas[n].state == SWIM_IN) {
            piranhas[n].state = SWIM_BACK;
            piranhas[n].count = 10;
            for (i = 0; i < 3; i++)
                speed[i] = -speed[i];
        } else if (piranhas[n].state == SWIM_BACK) {
            piranhas[n].state = SWIM_IN;
            piranhas[n].count = 10;
            HeadFor(fish, bone, 10);
        } else if (piranhas[n].state == LAST_BITE) {
            piranhas[n].state = DIVE;
            piranhas[n].count = 8;
            for (i = 0; i < 3; i++)
                speed[i] = MATRIX(fish)[FORWARD + i] * -0.125f;
            speed[1] = 0.0f;
        } else if (piranhas[n].state == DIVE) {
            piranhas[n].state = SWIM_OFF;
            piranhas[n].count = 110;
            for (i = 0; i < 3; i++)
                speed[i] = POSITION(fish)[i] / 110.0f;
        } else {
            piranhas[n].state = GONE;
            FLAGS(fish) |= HIDDEN;
            return;
        }
    }
    if (piranhas[n].state <= LAST_BITE) {
        Face(fish, bone[0] - POSITION(fish)[0], bone[1] - POSITION(fish)[1], bone[2] - POSITION(fish)[2]);
    } else if (piranhas[n].state == DIVE) {
        if (POSITION(fish)[1] > -0.05f)
            POSITION(fish)[1] -= 0.05f;
        Face(fish, -speed[0], -speed[1], -speed[2]);
    } else {
        float turn = piranhas[n].way ? WAVE : -WAVE, x = speed[0];

        speed[0] = x + speed[2] * turn;
        speed[2] -= x * turn;
        piranhas[n].turn += piranhas[n].way ? 1 : -1;
        if (piranhas[n].turn > piranhas[n].turns)
            piranhas[n].way = 0;
        else if (piranhas[n].turn < -piranhas[n].turns)
            piranhas[n].way = 1;
        Face(fish, speed[0], speed[1], speed[2]);
        if (piranhas[n].count < 20)
            POSITION(fish)[1] -= 0.1f;
    }
}

static void StartPiranha(int n, GameObject *body)
{
    static Vector3 middle;
    GameObject *fish = StillValid(&piranhas[n].model);
    float bone[4], *spot;
    int i;

    if (!fish)
        return;
    BonePosition(body, hunts[n].bone, &middle, (Vector3 *)bone);
    spot = POSITION(fish);
    for (i = 0; i < 3; i += 2) {
        float off = Spread(0.75f);

        spot[i] = bone[i] + off + (off < 0.0f ? -0.5f : 0.5f);
    }
    spot[1] = SURFACE;
    piranhas[n].state = SWIM_IN;
    piranhas[n].count = 15;
    piranhas[n].left = hunts[n].frames;
    piranhas[n].turn = 0;
    piranhas[n].turns = 5 + Random(10);
    piranhas[n].way = 1;
    HeadFor(fish, bone, 15);
    FLAGS(fish) = (FLAGS(fish) & ~HIDDEN) | HAS_POSITION | HAS_SPEED | HAS_ANGLES;
}

#define HIT_VOICE               69

static void PiranhasProcess(void)
{
    int frame, i, bite = 15, victim = eaten.object == BODY(1);

    Restored_StopScream();
    PlayerVoice(VOICES_OF(victim), HIT_VOICE);
    PlaySound(SPLASH_SOUND);
    for (frame = 0; frame < 420; frame++) {
        GameObject *body = StillValid(&eaten);

        if (!body)
            break;
        for (i = 0; i < FISH_COUNT; i++) {
            if (frame == hunts[i].start)
                StartPiranha(i, body);
            else if (frame > hunts[i].start)
                MovePiranha(i, body);
        }
        if (frame < 180 && frame == bite) {
            PlaySound(BITE_SOUND + Random(2));
            bite += 15 + Random(10);
        }
        WaitFrames(1.0f);
    }
    for (;;)
        WaitFrames(1000.0f);
}

static void Straighten(Fish *fish, GameObject *model)
{
    float **bone = **(float ****)((char *)model + 0x50);
    int i;

    if (fish->animation)
        ANIMATION_OBJECT(fish->animation).object = 0;
    for (i = 0; i < 12; i++)
        bone[0][i] = i % 5 == 0 ? 1.0f : 0.0f;
    for (i = 0; i < 4; i++)
        ((float *)bone)[BONE_TURN + i] = i == 3 ? 1.0f : 0.0f;
}

void Restored_Piranhas(void)
{
    Fish *fish = (Fish *)SCRIPT_ARGS[2];
    int i;

    eaten.object = (GameObject *)SCRIPT_ARGS[1];
    if (!eaten.object)
        return;
    eaten.id = eaten.object->id;
    for (i = 0; i < FISH_COUNT; i++) {
        GameObject *model = fish[i].model[SCRIPT_ARGS[3] ? 1 : 0];

        piranhas[i].state = GONE;
        piranhas[i].model.object = model;
        if (model) {
            piranhas[i].model.id = model->id;
            Straighten(&fish[i], model);
        }
    }
    KillProcesses(PIRANHA_PROCESS);
    CreateBigProcess(PIRANHA_PROCESS, PIRANHA_PRIORITY, PiranhasProcess, 0, 0);
}

#define ROUND_MUSIC             (0x5C / 4)
#define ROUND_END_MUSIC         (0x60 / 4)
#define ROUND                   (*(volatile int *)0x006602CC)
#define StopSound               ((int (*)(int handle))0x00315BD0)
int Game_StartSound(int a, int b, int c, int d, int e, float volume);
#define FIRST_SONG              ((5 << 16) | 0xFF34)
#define GOOD_SONGS              ((5 << 16) | 0xFF38)
#define EVIL_SONGS              ((5 << 16) | 0xFF3C)
#define GOOD_FINISH_HIM         ((5 << 16) | 0xFF3F)
#define EVIL_FINISH_HIM         ((5 << 16) | 0xFF36)
#define GOOD_END                ((5 << 16) | 0xFF35)
#define EVIL_END                ((5 << 16) | 0xFF37)

static int good_song, evil_song, evil_music;
int Restored_SoundRequest(int *request);

static void PlaySong(int id)
{
    static const signed char numbers[14] = { 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, -1, 1 };
    int request[14], i;

    for (i = 0; i < 14; i++)
        request[i] = numbers[i];
    request[1] = request[3] = 0x3F800000;
    if (STAGE_MUSIC_HANDLE && SoundStillPlaying(STAGE_MUSIC_HANDLE))
        StopSound(STAGE_MUSIC_HANDLE);
    STAGE_MUSIC_HANDLE = 0;
    request[0] = id;
    if (Restored_SoundRequest(request))
        STAGE_MUSIC_HANDLE = Game_StartSound(request[10], request[5], request[12], request[11], request[13],
                                       ((float *)request)[1]);
}

static void ChangeSide(int evil)
{
    evil_music = evil;
    STAGE_RECORD[FINISH_HIM_TUNE] = evil ? EVIL_FINISH_HIM : GOOD_FINISH_HIM;
    STAGE_RECORD[END_TUNE] = evil ? EVIL_END : GOOD_END;
}

static void RoundMusic(void)
{
    if (evil_music)
        PlaySong(EVIL_SONGS + evil_song);
    else if (ROUND < 2)
        PlaySong(FIRST_SONG);
    else
        PlaySong(GOOD_SONGS + good_song);
}

static void RoundEndMusic(void)
{
    PlaySong(STAGE_RECORD[END_TUNE]);
}

void Restored_ClearSongs(void)
{
    good_song = evil_song = evil_music = 0;
    if (CURRENT_STAGE == STAGE_YIN_YANG) {
        ChangeSide(0);
        STAGE_RECORD[ROUND_MUSIC] = (int)RoundMusic;
        STAGE_RECORD[ROUND_END_MUSIC] = (int)RoundEndMusic;
    }
}

void Restored_GoodSong(void)
{
    good_song = good_song < 3 ? good_song + 1 : 1;
    ChangeSide(0);
    PlaySong(GOOD_SONGS + good_song);
}

void Restored_EvilSong(void)
{
    PlaySong(EVIL_SONGS + evil_song);
    evil_song = evil_song < 2 ? evil_song + 1 : 0;
    ChangeSide(1);
}
