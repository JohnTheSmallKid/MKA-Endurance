#include "game.h"
#include "restored.h"

#define BLINK_EVERY             80
#define BLINK_FRAMES            9

#define FIRST_LOOK              70
#define ALTERNATE               0x80

#define PREVIEW(player)         (*(char *volatile *)((player) + 0x30))
#define PREVIEW_CHARACTER(player) (*(volatile int *)((player) + 0x2C))
#define PREVIEW_COSTUME(player) (*(volatile unsigned char *)((player) + 0x14))
#define BODY(fighter)           (*(char *volatile *)((fighter) + 0x30))
#define BONES(body)             (*(char ***)((body) + 0x50))
#define BONE_COUNT(body)        (*(int *)((body) + 0x54))
#define BONE_NUMBER(bone)       (*(int *)((bone) + 0x20))
#define BONE_POSITION(bone)     ((float *)((bone) + 0x90))
#define BONE_TURN(bone)         ((float *)((bone) + 0xC0))

typedef struct {
    unsigned char who, bone;
    signed char x, y, z, turn, turn_w;
} Move;

static const Move moves[] = {
#include "select_blinks.h"
};
#define MOVES                   ((int)(sizeof(moves) / sizeof(moves[0])))

static struct {
    char *body;
    int who, frame, shut;
} blinks[2];

static char *FindBone(char *body, int number)
{
    char **bones = BONES(body);
    int i;

    for (i = 0; i < BONE_COUNT(body); i++)
        if (bones[i] && BONE_NUMBER(bones[i]) == number)
            return bones[i];
    return 0;
}

static void MoveLids(char *body, int who, int way)
{
    float by = way / 1024.0f;
    char *bone;
    int i;

    for (i = 0; i < MOVES; i++) {
        if (moves[i].who != who)
            continue;
        bone = FindBone(body, moves[i].bone);
        if (!bone)
            continue;
        BONE_POSITION(bone)[0] += moves[i].x * by;
        BONE_POSITION(bone)[1] += moves[i].y * by;
        BONE_POSITION(bone)[2] += moves[i].z * by;
        if (moves[i].turn) {
            BONE_TURN(bone)[0] = way > 0 ? moves[i].turn / 127.0f : 0.0f;
            BONE_TURN(bone)[3] = way > 0 ? moves[i].turn_w / 127.0f : 1.0f;
        }
    }
}

void Restored_SelectBlink(char *player)
{
    int side = player == (char *)PLAYER_2, look = Restored_LookOn(player), who, shut;
    char *fighter = PREVIEW(player), *body = fighter ? BODY(fighter) : 0;

    if (!body || !BONES(body)) {
        blinks[side].body = 0;
        return;
    }
    who = look ? FIRST_LOOK + look : PREVIEW_CHARACTER(player) | ((PREVIEW_COSTUME(player) & 1) ? ALTERNATE : 0);
    if (body != blinks[side].body || who != blinks[side].who) {
        blinks[side].body = body;
        blinks[side].who = who;
        blinks[side].frame = 0;
        blinks[side].shut = 0;
    }
    if (++blinks[side].frame >= BLINK_EVERY)
        blinks[side].frame = 0;
    shut = blinks[side].frame >= BLINK_EVERY - BLINK_FRAMES;
    if (shut != blinks[side].shut) {
        MoveLids(body, who, shut ? 1 : -1);
        Restored_EyeGlow(body, !shut);
        blinks[side].shut = shut;
    }
}
