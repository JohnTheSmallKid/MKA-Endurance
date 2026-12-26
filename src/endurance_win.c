#include "game.h"
#include "endurance.h"

static void AwardKoins(Player *player);

#define WINNER_PAUSE_FRAMES     30.0f
#define WINNER_STANCE_BLEND     0.1f
#define BLAST_FLAGS             5
#define BLAST_DAMAGE            0.0f

static const float REJUVENATE_PERCENT[ENDURANCE_TOTAL_OPPONENTS] = {
    0, 0, 20, 0, 0, 20, 0, 0, 30, 0, 0, 30, 0, 50, 0
};

#define AiSkillNormally         ((int (*)(void *brain))0x002600E0)
#define BRAIN_SKILL(brain)      (*(int *)((char *)(brain) + 0x40))
#define BRAIN_LEVEL(brain)      (*(int *)((char *)(brain) + 0x18))
#define TOP_SKILL               8
#define HIDDEN_SKILL            9

#define REACTION_CHANCE(skill)  (((volatile int *)0x005AD6A0)[skill])
#define NORMAL_HIDDEN_CHANCE    90
#define ALWAYS                  1000

static const unsigned char SKILL_RANGE[4][2] = { { 0, 0 }, { 1, 4 }, { 3, 6 }, { 5, 8 } };

int Endurance_AiSkill(void *brain)
{
    int skill, first, last, difficulty;

    REACTION_CHANCE(HIDDEN_SKILL) = Endurance_ImpossibleArcade() ? ALWAYS : NORMAL_HIDDEN_CHANCE;
    if (GetGameMode() != GAME_MODE_ENDURANCE && !Endurance_ToughAi())
        return AiSkillNormally(brain);
#ifdef ENDURANCE_TEST
    BRAIN_SKILL(brain) = 0;
    BRAIN_LEVEL(brain) = 0;
    return 0;
#endif
    if (Endurance_ToughAi()) {
        BRAIN_SKILL(brain) = HIDDEN_SKILL;
        BRAIN_LEVEL(brain) = TOP_SKILL;
        return TOP_SKILL;
    }
    difficulty = Endurance_Difficulty();
    if (difficulty < 0 || difficulty > 3)
        difficulty = 1;
    first = SKILL_RANGE[difficulty][0];
    last = SKILL_RANGE[difficulty][1];
    skill = first + (last - first) * endurance_run.current_opponent / (ENDURANCE_TOTAL_OPPONENTS - 1);
    BRAIN_SKILL(brain) = skill;
    BRAIN_LEVEL(brain) = skill;
    return skill;
}

#define STATE_REJUVENATING      0x42B3
#define REJUVENATE_TIMEOUT      600
#define REJUVENATE_AFTER_FRAMES 90.0f

#define STATE_BLOWN_UP          0x4200
#define DEATH_TRAP_LINGER       180.0f

#define PART_LIFETIME           800
#define PART_SPIN_FAST          0.01f
#define PART_SPIN_SLOW          0.2f
#define PART_HEAD_SPIN          0.1f
#define FOREVER_FRAMES          60.0f

static Player *exploding_player;

static float WinnerProcess(void)
{
    WaitFrames(WINNER_PAUSE_FRAMES);
    StopMoving();
    PlayGrunt(1);
    if (ANIMATOR_FLIPPED(SELF_ANIMATOR))
        TakeStanceOtherSide(WINNER_STANCE_BLEND);
    else
        TakeStance(WINNER_STANCE_BLEND);
    ContinueAs(FIGHTER_BACK_TO_FIGHTING);
    return 0.0f;
}

static float BlastProcess(void)
{
    HitOpponentWithReaction(REACTION_BLAST_BACK, BLAST_FLAGS, BLAST_DAMAGE);
    return 1000.0f;
}

void Endurance_EffectAtBone(const char *name, int bank, void *body, int bone, Vector3 *offset)
{
    int id = FindEffect(name, bank);
    void *effect;
    Vector3 position;

    if (!id)
        return;
    effect = CreateEffect(id);
    if (!effect)
        return;
    BonePosition(body, bone, offset, &position);
    PlaceEffect(effect, 0x202, position.x, position.y, position.z);
    StartEffect(effect);
}

static void SetVelocity(void *part, Vector3 *velocity)
{
    if (part)
        SetPartVelocity(part, velocity);
}

static void SetVector(Vector3 *v, float x, float y, float z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

static void *Throw(void *body, int bone, Vector3 *offset, void *matrix, void *set,
                   int a5, int a7, float spin)
{
    Vector3 position;
    TurnByMatrix(&position, offset, matrix);
    return ThrowBodyPart(body, bone, &position, set, 1, a5, PART_LIFETIME, a7,
                         spin, PART_SPIN_FAST, PART_SPIN_SLOW);
}

static float ExplosionProcess(void)
{
    Player *player = exploding_player;
    Fighter *fighter = SELF_FIGHTER;
    void *body = SELF_BODY;
    void *matrix, *set, *part;
    Vector3 offset, velocity, zero, blood_direction, gore_offset, position;
    int bank;
    GameObject *object;

    SetVector(&zero, 0.0f, 0.0f, 0.0f);
    SetVector(&blood_direction, 0.0f, 0.2f, -0.4f);
    SetVector(&velocity, 0.1f, 0.0f, 0.0f);
    SetVector(&gore_offset, 0.0f, 0.6f, 0.0f);

    BoneMatrix(body, 9);
    matrix = BodyMatrix(body);

    SetFighterState(STATE_BLOWN_UP);
    BossLandingPrepare();
    BODY_FLAGS(body, 1) &= ~0x02;

    bank = (((GameObject *)body)->id == 0x1001) ? 1 : 2;
    Endurance_EffectAtBone("end_meatchunk_big", bank, body, 16, &gore_offset);
    Endurance_EffectAtBone("end_skinnmeat_small", bank, body, 16, &gore_offset);

    object = StillValid(FIGHTER_LEVEL_OBJECT(fighter));
    if (object) {
        GameObject *inner = StillValid((SavedObject *)((char *)object + 0x34));
        if (inner)
            HideObject(inner);
    }
    if (player->level_info)
        HideObject((GameObject *)(long)player->level_info);

    BonePosition(body, 0, &zero, &position);
    {
        int id = FindEffect("blade_flash", FIGHTER_CAMERA_SIDE(fighter) ? 2 : 1);
        void *flash = id ? CreateEffect(id) : 0;
        if (flash) {
            PlaceEffect(flash, 0x202, position.x, position.y + 0.5f, position.z);
            StartEffect(flash);
        }
    }

    if (IsGoreOff()) {
        HideFighter(fighter, 1);
        for (;;)
            WaitFrames(FOREVER_FRAMES);
    }

    set = GetBodyPartSet(player, 3, 0x6028);
    if (set) {
        SetVector(&offset, 0.005f, 0.09f, 0.005f);
        part = Throw(body, 4, &offset, matrix, set, 3, 1, -0.003f);
        SetVector(&velocity, 0.45f, 0.0f, 0.1f);
        SetVelocity(part, &velocity);
        ClearVector(&velocity);
        HideBodyBone(body, 4, 0);

        blood_direction.x = 1.0f;
        offset.x = 0.05f;
        part = Throw(body, 5, &offset, matrix, set, 3, 1, -0.006f);
        SetVelocity(part, &velocity);
        HideBodyBone(body, 5, 0);
        blood_direction.x = 1.0f;
        StartBloodGusher(GUSHER_TABLE, fighter, body, 15, &zero, &blood_direction);
        if (part)
            StartPartBlood(256, 15, fighter, part);

        SetVector(&offset, 0.03f, 0.11f, 0.02f);
        part = Throw(body, 6, &offset, matrix, set, 3, 1, -0.008f);
        velocity.z = 0.04f;
        SetVelocity(part, &velocity);
        ClearVector(&velocity);
        HideBodyBone(body, 6, 0);

        SetVector(&offset, -0.01f, 0.1f, 0.01f);
        part = Throw(body, 1, &offset, matrix, set, 3, 1, -0.006f);
        SetVelocity(part, &velocity);
        HideBodyBone(body, 1, 0);

        blood_direction.x = -1.0f;
        SetVector(&offset, -0.01f, 0.085f, 0.01f);
        part = Throw(body, 2, &offset, matrix, set, 2, 1, -0.002f);
        velocity.x = 0.55f;
        SetVelocity(part, &velocity);
        ClearVector(&velocity);
        HideBodyBone(body, 2, 0);
        blood_direction.x = -1.0f;
        StartBloodGusher(GUSHER_TABLE, fighter, body, 17, &zero, &blood_direction);
        if (part)
            StartPartBlood(256, 17, fighter, part);

        SetVector(&offset, -0.035f, 0.012f, -0.03f);
        part = Throw(body, 3, &offset, matrix, set, 3, 1, -0.009f);
        SetVelocity(part, &velocity);
        HideBodyBone(body, 3, 0);

        SetVector(&offset, 0.05f, -0.02f, 0.0f);
        Throw(body, 10, &offset, matrix, set, 3, 1, -0.006f);
        HideBodyBone(body, 10, 0);
        SetVector(&offset, 0.035f, 0.02f, 0.0f);
        Throw(body, 11, &offset, matrix, set, 3, 1, -0.006f);
        HideBodyBone(body, 11, 0);
        SetVector(&offset, 0.065f, -0.02f, 0.02f);
        part = Throw(body, 12, &offset, matrix, set, 3, 1, -0.006f);
        HideBodyBone(body, 12, 0);
        if (part)
            StartPartBlood(256, 1, fighter, part);

        SetVector(&offset, -0.05f, 0.08f, -0.04f);
        Throw(body, 7, &offset, matrix, set, 3, 1, -0.006f);
        HideBodyBone(body, 7, 0);
        SetVector(&offset, -0.08f, 0.1f, 0.0f);
        Throw(body, 8, &offset, matrix, set, 3, 1, -0.006f);
        HideBodyBone(body, 8, 0);
        SetVector(&offset, -0.03f, 0.03f, 0.05f);
        Throw(body, 9, &offset, matrix, set, 3, 1, -0.006f);
        HideBodyBone(body, 9, 0);
        blood_direction.x = -1.0f;
        StartBloodGusher(GUSHER_TABLE, fighter, body, 2, &zero, &blood_direction);

        SetVector(&offset, 0.0f, 0.22f, 0.0f);
        TurnByMatrix(&position, &offset, matrix);
        part = ThrowBodyPart(body, 0, &position, set, 1, 2, PART_LIFETIME, 1,
                             -0.004f, PART_HEAD_SPIN, PART_SPIN_SLOW);
        ClearVector(&velocity);
        velocity.z = 0.085f;
        SetVelocity(part, &velocity);
        HideBodyBone(body, 0, 0);
        if (part)
            StartPartBlood(256, 16, fighter, part);

        SetVector(&offset, 0.0f, 0.05f, -0.03f);
        TurnByMatrix(&position, &offset, matrix);
        part = ThrowBodyPart(body, 14, &position, set, 1, 4, PART_LIFETIME, 0,
                             -0.01f, PART_HEAD_SPIN, PART_SPIN_SLOW);
        ClearVector(&velocity);
        velocity.x = -0.185f;
        velocity.z = 0.02f;
        SetVelocity(part, &velocity);
        HideBodyBone(body, 14, 1);

        ClearVector(&position);
        part = DetachBodyPart(body, 13, 1);
        position.y = -1000.0f;
        if (part)
            SetPartForce(part, &position);
    }

    for (;;)
        WaitFrames(FOREVER_FRAMES);
    return 0.0f;
}

static void StartExplosion(Player *loser)
{
    Fighter *fighter = loser->fighter;
    GameObject *brain;

    if (!fighter || !loser->body || !loser->process)
        return;
    BODY_FLAGS(loser->body, 1) &= ~0x40;
    DropFighterItems(fighter, 1, FIGHTER_ITEMS(fighter));
    HideFighterExtras(fighter);
    PrepareBodyParts(loser);
    brain = StillValid(FIGHTER_BRAIN(fighter));
    if (brain)
        SetProcessFunction(brain, DO_NOTHING);
    exploding_player = loser;
    StartProcess(loser->process, (void (*)(void))ExplosionProcess);
}

static void SetStateOf(Fighter *fighter, int state)
{
    FIGHTER_PREVIOUS_STATE(fighter) = FIGHTER_STATE(fighter);
    FIGHTER_STATE(fighter) = state;
    if (!state)
        FIGHTER_STATE_TIME(fighter) = 0;
}

static void WaitOutRejuvenate(Player *player)
{
    int frames, text = 1;

    Endurance_StartRejuvenateText();
    for (frames = 0; frames < REJUVENATE_TIMEOUT && player->fighter &&
                     FIGHTER_STATE(player->fighter) == STATE_REJUVENATING; frames++) {
        text = text && Endurance_StepRejuvenateText();
        WaitFrames(1.0f);
    }
    for (frames = 0; frames < REJUVENATE_AFTER_FRAMES || text; frames++) {
        text = text && Endurance_StepRejuvenateText();
        WaitFrames(1.0f);
    }
}

static void Rejuvenate(Player *player)
{
    float percent = REJUVENATE_PERCENT[endurance_run.current_opponent];

    player->health += player->max_health * (percent / 100.0f);
    if (player->health > player->max_health)
        player->health = player->max_health;
    if (percent <= 0.0f || !player->fighter)
        return;

    Trace(TRACE_REJUVENATE);
    SetStateOf(player->fighter, STATE_REJUVENATING);
    WaitOutRejuvenate(player);
}

static void ClearDeathFlag(void)
{
    if (PLAYER_1->body)
        BODY_FLAGS(PLAYER_1->body, 1) &= ~0x20;
    if (PLAYER_2->body)
        BODY_FLAGS(PLAYER_2->body, 1) &= ~0x20;
}

int Endurance_WinSequence(void)
{
    Player *player = endurance_run.player;
    Player *winner, *loser;
    int killed_by_stage = (GAME_FLAGS_0 & STAGE_KILL_FLAG) != 0;
    int frames;

    if (ROUND_WINNER == 1) {
        winner = PLAYER_1;
        loser = PLAYER_2;
    } else if (ROUND_WINNER == 2) {
        winner = PLAYER_2;
        loser = PLAYER_1;
    } else {
        return 0;
    }
    if (loser->character == BLAZE && loser != player)
        return 0;

    Trace(TRACE_WIN_START);
    for (frames = 0; frames < 120 && player->fighter && FIGHTER_BUSY(player->fighter); frames++)
        StepBusyFighter(player->fighter);

    if (winner->process)
        StartProcess(winner->process, (void (*)(void))WinnerProcess);
    if (!killed_by_stage && loser->process)
        StartProcess(loser->process, (void (*)(void))BlastProcess);
    WaitFrames(1.0f);

    Endurance_SaveDeathSpot(loser, player);
    ClearDeathFlag();
    if (!killed_by_stage)
        StartExplosion(loser);
    Trace(TRACE_WIN_EXPLODED);

    if (winner == player) {
        Endurance_ShowDefeated(endurance_run.opponents_defeated + 1);
        AwardKoins(player);
        if (!killed_by_stage)
            Rejuvenate(player);
        else
            WaitFrames(DEATH_TRAP_LINGER);
    } else {
        Endurance_ShowResults(endurance_run.opponents_defeated, endurance_run.current_opponent);
    }
    Trace(TRACE_WIN_DONE);
    return 1;
}

#define KoinReward              ((int (*)(int rung))0x00334410)
#define AddKoins                ((void (*)(int side, int koins))0x001824B0)
#define ShowKoins               ((void (*)(int side, int x, int y, int koins, int frames, int flags))0x00261530)
#define PROFILE_SIGNED_IN(side) (*(volatile int *)((side) ? 0x0064E914 : 0x0064E920))
#define KOIN_RUNGS              9
#define KOIN_COUNTER_Y          70
#define KOIN_COUNTER_FRAMES     900
#define KOIN_COUNTER_SIDE_0     132
#define KOIN_COUNTER_SIDE_1     140
#define KOIN_COUNTER_INSET      25
#define SOUND_KOINS             0x2510
#define KOIN_WAIT               60.0f

static void AwardKoins(Player *player)
{
    int rung = endurance_run.current_opponent < KOIN_RUNGS ? endurance_run.current_opponent : KOIN_RUNGS - 1;
    int koins = KoinReward(rung), side = player->side;

    if (PROFILE_SIGNED_IN(side) != 1 || koins <= 0)
        return;
    if (side)
        ShowKoins(1, SCREEN_WIDTH - KOIN_COUNTER_INSET, KOIN_COUNTER_Y, koins, KOIN_COUNTER_FRAMES, KOIN_COUNTER_SIDE_1);
    else
        ShowKoins(0, 0, KOIN_COUNTER_Y, koins, KOIN_COUNTER_FRAMES, KOIN_COUNTER_SIDE_0);
    AddKoins(side, koins);
    PlaySound(SOUND_KOINS);
    WaitFrames(KOIN_WAIT);
}

static float RejuvenatePlayerProcess(void)
{
    Player *player = endurance_run.player;
    int frames;

    WaitFrames(WINNER_PAUSE_FRAMES);
    for (frames = 0; frames < REJUVENATE_TIMEOUT && player->fighter &&
                     FIGHTER_STATE(player->fighter) == STATE_REJUVENATING; frames++)
        WaitFrames(1.0f);
    StopMoving();
    PlayGrunt(1);
    TakeStanceOtherSide(WINNER_STANCE_BLEND);
    ContinueAs(FIGHTER_BACK_TO_FIGHTING);
    return 0.0f;
}

static float RejuvenateCpuProcess(void)
{
    Player *player = endurance_run.player;
    int frames;

    HitOpponentWithReaction(REACTION_REJUVENATE, BLAST_FLAGS, BLAST_DAMAGE);
    WaitFrames(WINNER_PAUSE_FRAMES);
    for (frames = 0; frames < REJUVENATE_TIMEOUT && player->fighter &&
                     FIGHTER_STATE(player->fighter) == STATE_REJUVENATING; frames++)
        WaitFrames(1.0f);
    StopMoving();
    PlayGrunt(1);
    if (ANIMATOR_FLIPPED(SELF_ANIMATOR))
        TakeStanceOtherSide(1.0f);
    else
        TakeStance(1.0f);
    ContinueAs(FIGHTER_BACK_TO_FIGHTING);
    return 0.0f;
}

int Endurance_RejuvenateAtRoundStart(void)
{
    Player *player = endurance_run.player;
    Player *cpu = endurance_run.cpu;
    int beaten = endurance_run.current_opponent - 1;
    float percent;

    if (beaten < 0 || beaten >= ENDURANCE_TOTAL_OPPONENTS)
        return 0;
    percent = REJUVENATE_PERCENT[beaten];
    player->health += player->max_health * (percent / 100.0f);
    if (player->health > player->max_health)
        player->health = player->max_health;
    if (percent <= 0.0f || !player->fighter)
        return 0;

    Trace(TRACE_REJUVENATE);
    SetStateOf(player->fighter, STATE_REJUVENATING);
    if (player->process)
        StartProcess(player->process, (void (*)(void))RejuvenatePlayerProcess);
    if (cpu->process)
        StartProcess(cpu->process, (void (*)(void))RejuvenateCpuProcess);
    WaitOutRejuvenate(player);
    return 1;
}
