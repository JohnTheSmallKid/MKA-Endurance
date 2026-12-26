#include "game.h"
#include "restored.h"

#define FACE_SLOTS(side)        ((volatile unsigned int *)((side) ? 0x0065D600 : 0x0065C930))
#define FACES_PROCESS           0x7E06
#define FACES_PRIORITY          32

enum { REST, BLINK, GRIN, PAIN, PSYCHO, SNARL, FACES };

#define STATE_ATTACKING         0x1200
#define PAIN_FRAMES             28
#define SNARL_FRAMES            10
#define BLINK_FRAMES            6
#define BLINK_EVERY             170

#define SKULL_SCORPION          8
#define MONSTER                 14

#define FIELD(p, offset)        (*(volatile unsigned int *)((char *)(p) + (offset)))
#define FACE_PROCESS(fighter)   FIELD(fighter, 0x90)
#define FACE_PROCESS_ID(fighter) FIELD(fighter, 0x94)
#define ProcessData             ((char *(*)(GameObject *process))0x0012E930)
#define PlayFaceProcess         ((void (*)(void))0x00159660)

typedef struct {
    unsigned int slots[FACES];
    unsigned int written;
    float health;
    int pain, snarl, blink;
    int moved;
} Face;

static Face faces[2];

#define EFFECT_HEAPS            ((volatile unsigned int *)0x0064EC4C)
#define FIRST_BLOCK(heap)       FIELD(heap, 0x08)
#define NEXT_BLOCK(block)       FIELD(block, 0x04)
#define BLOCK_SIZE(block)       FIELD(block, 0x08)
#define EFFECT_SIZE             0x8B0
#define EFFECT_OWNER(block)     FIELD(block, 0x10)
#define EFFECT_COLOUR(block)    ((volatile int *)((block) + 0x120))
#define MOST_BLOCKS             8000
#define IS_POINTER(p)           ((p) >= 0x00100000 && (p) < 0x02000000 && !((p) & 3))

static int glow_off[2];

static void HeapEyeGlow(unsigned int heap, char *body, int on)
{
    volatile int *colour;
    unsigned int block;
    int i, alpha;

    if (!IS_POINTER(heap))
        return;
    block = FIRST_BLOCK(heap);
    for (i = 0; i < MOST_BLOCKS && IS_POINTER(block); i++, block = NEXT_BLOCK(block)) {
        if (BLOCK_SIZE(block) != EFFECT_SIZE || EFFECT_OWNER(block) != (unsigned int)body)
            continue;
        colour = EFFECT_COLOUR(block);
        if (colour[0] == 200 && colour[1] == 200 && colour[2] == 200)
            alpha = 112;
        else if (colour[0] == 240 && colour[1] == 240 && colour[2] == 140)
            alpha = 128;
        else
            continue;
        if (colour[3] == (on ? 0 : alpha))
            colour[3] = on ? alpha : 0;
    }
}

void Restored_EyeGlow(char *body, int on)
{
    if (!body)
        return;
    HeapEyeGlow(EFFECT_HEAPS[0], body, on);
    HeapEyeGlow(EFFECT_HEAPS[1], body, on);
}

static int IsFace(unsigned int animation, const char *word)
{
    const char *name = (const char *)animation;
    int i, j;

    if (animation < 0x00100000 || animation >= 0x02000000 || (animation & 3))
        return 0;
    if (name[0] != 'M' || name[1] != 'K' || name[2] != 'A')
        return 0;
    for (i = 4; i < 24 && name[i]; i++) {
        for (j = 0; word[j] && (name[i + j] | 0x20) == word[j]; j++)
            ;
        if (!word[j])
            return 1;
    }
    return 0;
}

static void ReadSlots(int side, Face *face)
{
    static const char *const words[FACES] = { "rest", "blin", "grin", "pain", "psyc", "snar" };
    volatile unsigned int *slots = FACE_SLOTS(side);
    int i;

    for (i = 0; i < FACES; i++)
        face->slots[i] = slots[i];
    face->written = slots[REST];
    if (!IsFace(slots[REST], words[REST]))
        face->slots[REST] = 0;
    for (i = 1; i < FACES; i++)
        if (!IsFace(slots[i], words[i]))
            face->slots[i] = 0;
}

static int SlotsChanged(int side, const Face *face)
{
    volatile unsigned int *slots = FACE_SLOTS(side);
    int i;

    if (slots[REST] != face->written)
        return 1;
    for (i = 1; i < FACES; i++)
        if (face->slots[i] && slots[i] != face->slots[i])
            return 1;
    return 0;
}

static int HasFace(Player *player)
{
    int look = Restored_LookOn((char *)player);

    return look != SKULL_SCORPION && look != MONSTER;
}

static void PlayFace(char *fighter, unsigned int animation)
{
    unsigned int process = FACE_PROCESS(fighter);
    char *data;

    if (!process || FIELD(process, 4) != FACE_PROCESS_ID(fighter))
        return;
    data = ProcessData((GameObject *)process);
    if (!data)
        return;
    FIELD(data, 0xF0) = animation;
    FIELD(data, 0xF4) = animation;
    *(float *)(data + 0xF8) = 1.0f;
    *(float *)(data + 0xD4) = 1.0f;
    FIELD(data, 0x104) = 0;
    SetProcessFunction((GameObject *)process, PlayFaceProcess);
}

static void MoveFace(Player *player)
{
    int side = player->side != 0, want = REST, state;
    Face *face = &faces[side];

    if (SlotsChanged(side, face))
        ReadSlots(side, face);
    if (!face->slots[REST] || !player->fighter || !HasFace(player))
        return;

    state = FIGHTER_STATE(player->fighter);
    if (player->health < face->health)
        face->pain = PAIN_FRAMES;
    face->health = player->health;
    if (state == STATE_ATTACKING)
        face->snarl = SNARL_FRAMES;
    if (++face->blink >= BLINK_EVERY + 37 * side)
        face->blink = 0;

    if (state == STATE_WIN_POSE)
        want = GRIN;
    else if (face->pain || player->health <= 0.0f)
        want = PAIN;
    else if (face->snarl)
        want = SNARL;
    else if (face->blink < BLINK_FRAMES)
        want = BLINK;
    if (face->pain)
        face->pain--;
    if (face->snarl)
        face->snarl--;

    if (!face->slots[want])
        want = REST;
    if (face->written != face->slots[want]) {
        face->written = face->slots[want];
        FACE_SLOTS(side)[REST] = face->written;
    }
    if ((player->character == ERMAC || player->character == FUJIN) && glow_off[side] != (want == BLINK)) {
        glow_off[side] = want == BLINK;
        Restored_EyeGlow((char *)FIELD(player->fighter, 0x30), !glow_off[side]);
    }
    if (want != REST || face->moved)
        PlayFace((char *)player->fighter, face->written);
    face->moved = want != REST;
}

static void FacesProcess(void)
{
    for (;;) {
        MoveFace(PLAYER_1);
        MoveFace(PLAYER_2);
        WaitFrames(1.0f);
    }
}

void Restored_Faces(void)
{
    if (!FindProcess(FACES_PROCESS))
        CreateProcess(FACES_PROCESS, FACES_PRIORITY, FacesProcess, 0, 0);
}
