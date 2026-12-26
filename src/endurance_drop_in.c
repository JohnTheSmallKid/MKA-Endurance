#include "game.h"
#include "endurance.h"

#define START_HEIGHT_ABOVE_PLAYER    4.0f
#define FALL_BLEND                  1.0f
#define FALL_START_FRAME            27.0f
#define FALL_PLAYBACK_SPEED         1.1f
#define FALL_RISE                   -0.05f
#define FALL_GRAVITY                -0.02f
#define FRAME_CAMERA_FOLLOWS        30.0f
#define FRAME_FALL_ENDS             45.0f
#define LANDING_SHAKE_STRENGTH      3
#define LANDING_SHAKE_AMOUNT        0.03f
#define LANDING_PAUSE_FRAMES        30.0f
#define GET_UP_START_SPEED          0.1f
#define GET_UP_FULL_SPEED           0.8f
#define GET_UP_SPEED_STEP           0.1f
#define GET_UP_STEP_FRAMES          4.0f
#define FRAME_GOT_UP                84.0f
#define STANCE_BLEND                0.1f
#define PLAYER_STANCE_BLEND          0.05f

#define TOO_CLOSE_PLAYER             2.7f
#define TOO_CLOSE_OPPONENT          2.9f
#define ROOM_NEEDED_BEHIND          1.2f
#define PLAYER_GIVE_SPACE_DELAY      15.0f
#define BOSS_GIVE_SPACE_DELAY       10.0f
#define HOP_BLEND                   0.2f
#define HOP_SPEED_OPPONENT          1.2f
#define HOP_FRAMES_BEFORE_END       10.0f
#define BOSS_STOMP_SPEED            0.9f
#define BOSS_STOMP_FIELD_78         1.5f
#define SOUND_BOSS_STOMP            0x91902
#define SOUND_GROUP_BOSS_STOMP      12
#define STATE_GIVING_SPACE          0x2004
#define STATE_BOSS_STOMP            0x6208

#define DROP_IN_STATE               0x3202
#define DROP_IN_SHOW_TIMEOUT        60

#define GRUNT_SMALL                 0
#define GRUNT_BIG                   1

static int IsBoss(int character)
{
    return character == BLAZE || character == ONAGA || character == GORO ||
           character == KINTARO || character == MOLOCH || character == MOTARO;
}

static void WaitIfAlreadyRanThisFrame(void)
{
    if (ANIMATOR_LAST_RUN(SELF_ANIMATOR) == FRAME_COUNTER)
        WaitFrames(1.0f);
}

static float FightersDistanceSquared(void)
{
    Vector3 *a = BODY_POSITION(PLAYER_1->body);
    Vector3 *b = BODY_POSITION(PLAYER_2->body);
    float dx = a->x - b->x, dz = a->z - b->z;
    return dx * dx + dz * dz;
}

static void BossStomp(int is_player)
{
    char *move_set = FIGHTER_MOVE_SET(SELF_FIGHTER);
    char *animator = SELF_ANIMATOR;
    void *effect;

    if (is_player)
        WaitFrames(BOSS_GIVE_SPACE_DELAY);
    WaitIfAlreadyRanThisFrame();
    BossLandingPrepare();
    effect = move_set ? *(void **)(move_set + 0x1A0) : 0;
    if (effect)
        StartFighterEffect(effect, BOSS_LANDING_EFFECT);
    PlaySoundGroup(SOUND_GROUP_BOSS_STOMP);
    BossLandingPush(HOP_BLEND);
    SetFighterState(STATE_BOSS_STOMP);
    ANIMATOR_FLAGS(animator) |= 0x40;
    PlaySound(SOUND_BOSS_STOMP);
    PlayAnimationBlended(ANIMATIONS[ANIMATION_BOSS_STOMP], 3, HOP_BLEND);
    ANIMATOR_SPEED(animator) = BOSS_STOMP_SPEED;
    ANIMATOR_FIELD_7C(animator) = 0.0f;
    ANIMATOR_FIELD_78(animator) = BOSS_STOMP_FIELD_78;
    WaitAnimationFrames(12.0f);
    ResetAnimation();
    WaitAnimationFrames(17.0f);
    StopMoving();
    PlayGrunt(GRUNT_BIG);
    TakeStanceOtherSide(STANCE_BLEND);
    RememberMove(STATE_BOSS_STOMP, 40);
}

static void HopBack(int is_player)
{
    FaceOpponent();
    StopMoving();
    SetAnimationSpeed(1.0f);
    if (!is_player)
        SetAnimationSpeed(HOP_SPEED_OPPONENT);
    PlayAnimationBlended(ANIMATIONS[ANIMATION_GIVE_SPACE], 3, HOP_BLEND);
    SetFighterState(STATE_GIVING_SPACE);
    WaitAnimationFrames(21.0f);
    PlayGrunt(GRUNT_SMALL);
    WaitAnimationFrames(52.0f);
    PlayGrunt(GRUNT_SMALL);
    WaitAnimationFrames(76.0f);
    PlayGrunt(GRUNT_BIG);
    WaitAnimationFrames(94.0f);
    PlayGrunt(GRUNT_SMALL);
    WaitAnimationFrames(112.0f);
    PlayGrunt(GRUNT_BIG);
    WaitUntilFramesBeforeEnd(HOP_FRAMES_BEFORE_END);
    TakeStance(STANCE_BLEND);
}

static void GiveSpace(int is_player)
{
    float too_close = is_player ? TOO_CLOSE_PLAYER : TOO_CLOSE_OPPONENT;

    if (FightersDistanceSquared() >= too_close * too_close)
        return;
    if (SpaceBehind() <= ROOM_NEEDED_BEHIND)
        return;

    if (is_player)
        WaitFrames(PLAYER_GIVE_SPACE_DELAY);
    if (IsBoss(FIGHTER_CHARACTER(SELF_FIGHTER)))
        BossStomp(is_player);
    else
        HopBack(is_player);
}

static float DropInProcess(void)
{
    void *body = SELF_BODY;
    Vector3 position = *BODY_POSITION(body);
    float speed;
    int flags;

    Trace(TRACE_DROP_IN_BEGIN);

    position.y = BODY_POSITION(OPPONENT_BODY)->y + START_HEIGHT_ABOVE_PLAYER;
    SetFighterPosition(body, &position, BODY_FACING(body));
    BODY_FLOOR(body) = BODY_FLOOR(OPPONENT_BODY);

    SetFighterState(DROP_IN_STATE);
    ResetAnimation();
    BODY_FLAGS(body, 1) &= ~0x02;

    WaitIfAlreadyRanThisFrame();
    if (SELF_BRAIN)
        SetProcessFunction(SELF_BRAIN, DO_NOTHING);

    flags = IsOpponentBehind() ? 8 : 0;
    PlayAnimation(ANIMATIONS[ANIMATION_DROP_IN], flags | 3, FALL_BLEND, FALL_START_FRAME);
    FaceOpponent();
    SetAnimationSpeed(FALL_PLAYBACK_SPEED);
    SetAirMotion(FALL_RISE, FALL_GRAVITY);

    {
        int frames;
        WaitFrames(1.0f);
        for (frames = 0; !Endurance_DropInMayShow && frames < DROP_IN_SHOW_TIMEOUT; frames++)
            WaitFrames(1.0f);
    }
    WaitFrames(1.0f);
    UpdateBody(body);
    UpdateBodyPose(body);
    Endurance_HiddenFighter = 0;
    if (BODY_IS_HIDDEN(body))
        ShowFighter(SELF_FIGHTER);
    WaitAnimationFrames(FRAME_CAMERA_FOLLOWS);

    SetCameraMode(0, CAMERA_FOLLOW_FIGHT, 1);
    WaitAnimationFrames(FRAME_FALL_ENDS);
    WaitUntilLanded();
    Trace(TRACE_DROP_IN_LANDED);

    StopMoving();
    {
        Vector3 at_feet = { 0.0f, 0.0f, 0.0f };
        int bank = (((GameObject *)body)->id == 0x1001) ? 1 : 2;
        Endurance_EffectAtBone("punch_ground", bank, body, 0, &at_feet);
    }
    PlaySound(SOUND_GROUND_POUND);
    ShakeCamera(LANDING_SHAKE_STRENGTH, LANDING_SHAKE_AMOUNT);
    WaitFrames(LANDING_PAUSE_FRAMES);

    for (speed = GET_UP_START_SPEED; speed < GET_UP_FULL_SPEED; speed += GET_UP_SPEED_STEP) {
        SetAnimationSpeed(speed);
        AnimateFrames(GET_UP_STEP_FRAMES);
    }
    WaitAnimationFrames(FRAME_GOT_UP);
    SetAnimationSpeed(1.0f);
    if (IsOpponentBehind())
        TakeStanceOtherSide(STANCE_BLEND);
    else
        TakeStance(STANCE_BLEND);

    Hud_RestoreSide(FIGHTER_HUD_INFO(SELF_FIGHTER), FIGHTER_CAMERA_SIDE(SELF_FIGHTER));

    GiveSpace(0);
    Trace(TRACE_DROP_IN_END);

    Endurance_DropInFinished = 1;
    ContinueAs(FIGHTER_BACK_TO_FIGHTING);
    return 0.0f;
}

static float PlayerWaitProcess(void)
{
    Trace(TRACE_PLAYER_WAIT);
    StopMoving();
    PlayGrunt(GRUNT_BIG);
    if (ANIMATOR_FLIPPED(SELF_ANIMATOR))
        TakeStanceOtherSide(PLAYER_STANCE_BLEND);
    else
        TakeStance(PLAYER_STANCE_BLEND);

    GiveSpace(1);
    Trace(TRACE_PLAYER_SPACED);

    while (GAME_FLAGS_0 & ROUND_OVER_FLAG)
        WaitFrames(1.0f);

    Trace(TRACE_PLAYER_RELEASED);
    Endurance_PlayerReady = 1;
    ContinueAs(FIGHTER_BACK_TO_FIGHTING);
    return 0.0f;
}

volatile int Endurance_DropInFinished, Endurance_PlayerReady, Endurance_DropInMayShow;
Fighter *volatile Endurance_HiddenFighter;

void Endurance_StartDropIn(Player *player, Player *cpu)
{
    Endurance_DropInMayShow = 0;
    Endurance_DropInFinished = !cpu->process;
    Endurance_PlayerReady = !player->process;
    if (player->process)
        StartProcess(player->process, (void (*)(void))PlayerWaitProcess);
    if (cpu->process)
        StartProcess(cpu->process, (void (*)(void))DropInProcess);
}
