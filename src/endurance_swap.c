#include "game.h"
#include "endurance.h"

#define WIN_POSE_TIMEOUT        600

#define STARTUP_TIMEOUT_FRAMES  300
#define BUSY_TIMEOUT_FRAMES     120
#define SOUND_NEXT_OPPONENT     ENDURANCE_SOUND(0x9198B)

static void TestOpponentHealth(Player *cpu)
{
#ifdef ENDURANCE_TEST
    cpu->health = cpu->max_health * 0.02f;
#else
    (void)cpu;
#endif
}

static int match_won_after_win;
static int impossible_round_only;

int Endurance_IsMatchWon(Player *winner, int rounds_needed)
{
    if (!InEndurance())
        return winner->round_wins >= rounds_needed;

    impossible_round_only = winner == endurance_run.player && Endurance_ImpossibleRoundsLeft();
    if (impossible_round_only) {
        winner->round_wins--;
        match_won_after_win = 0;
        return 0;
    }

    if (winner == endurance_run.player && endurance_run.current_opponent >= ENDURANCE_RANDOM_OPPONENTS) {
        match_won_after_win = 0;
        GAME_FLAGS_1 |= GAME_BEATEN_FLAG;
        return 1;
    }

    match_won_after_win = (winner != endurance_run.player) ||
                                endurance_run.current_opponent >= ENDURANCE_RANDOM_OPPONENTS - 1;
    return 0;
}

static void MarkMatchWon(void)
{
    Player *winner = (ROUND_WINNER == 1) ? PLAYER_1 : PLAYER_2;

    MATCH_WINNER = ROUND_WINNER;
    GAME_FLAGS_1 |= MATCH_OVER_FLAG;
    winner->match_wins++;
    if (winner->fighter && winner->fighter->opponent) {
        char *info = *(char **)((char *)winner->fighter->opponent + 0x18);
        if (info)
            *(int *)(info + 0x20) = 0;
    }
}

static Fighter *FighterOf(Player *player)
{
    return player->fighter;
}

static void DeleteBothFightersObjects(void)
{
    if (PLAYER_1->fighter)
        DeleteFighterObjects(PLAYER_1->fighter);
    if (PLAYER_2->fighter)
        DeleteFighterObjects(PLAYER_2->fighter);
}

static void ClearRoundLeftovers(void)
{
    KillProcesses(0x2026);
    if (PLAYER_1->fighter)
        FIGHTER_FIELD_CAC(PLAYER_1->fighter) = 0;
    if (PLAYER_2->fighter)
        FIGHTER_FIELD_CAC(PLAYER_2->fighter) = 0;
}

static void ReplaceNameLabel(Player *player)
{
    SavedObject *label = (player->side == 0) ? PLAYER_1_NAME_LABEL : PLAYER_2_NAME_LABEL;
    GameObject *old_label = StillValid(label);
    GameObject *new_label;
    const char *name;
    int x = HUD_SIDE_MARGIN + 36;

    if (old_label)
        DestroyObject(old_label);
    label->object = 0;
    label->id = 0;

    if (player->character == CREATED_FIGHTER)
        name = GetKreatedFighterName(player->side);
    else
        name = Restored_NameOf((char *)player, CHARACTER_NAMES[player->character * CHARACTER_NAMES_STRIDE]);

    if (player->side == 0)
        new_label = CreateTextLeft(NAME_LABEL_ID, NAME_LABEL_FONT, name, x, NAME_LABEL_Y, NAME_LABEL_LAYER);
    else
        new_label = CreateTextRight(NAME_LABEL_ID, NAME_LABEL_FONT, name, SCREEN_WIDTH - x, NAME_LABEL_Y, NAME_LABEL_LAYER);

    if (new_label) {
        GameObject *other = StillValid(player->side == 0 ? PLAYER_2_NAME_LABEL : PLAYER_1_NAME_LABEL);
        *((unsigned char *)new_label + 12) &= ~1;
        if (other)
            TEXT_Y(new_label) = TEXT_Y(other);
        label->object = new_label;
        label->id = new_label->id;
    }
}

static int StillStartingUp(Player *player)
{
    if (!player->process)
        return 0;
    return PROCESS_FUNCTION(player->process) == FIGHTER_STARTUP;
}

static void ForgetOpponent(Fighter *fighter, void *own_body)
{
    if (!fighter)
        return;
    fighter->opponent_process = 0;
    fighter->opponent_process_id = 0;
    fighter->opponent = 0;
    fighter->opponent_body = own_body;
}

static void LinkFighters(Player *player, Player *cpu)
{
    Fighter *player_fighter = FighterOf(player);
    Fighter *new_fighter = FighterOf(cpu);
    int frames;

    for (frames = 0; frames < STARTUP_TIMEOUT_FRAMES; frames++) {
        if (new_fighter && new_fighter->opponent == player_fighter && !StillStartingUp(cpu))
            break;
        WaitFrames(1.0f);
        new_fighter = FighterOf(cpu);
    }

    if (cpu->process) {
        player_fighter->opponent_process = cpu->process;
        player_fighter->opponent_process_id = cpu->process->id;
    } else {
        player_fighter->opponent_process = 0;
        player_fighter->opponent_process_id = 0;
    }
    player_fighter->opponent = new_fighter;
    player_fighter->opponent_body = cpu->body;
}

static void WaitUntilNotBusy(Fighter *fighter)
{
    int frames;
    for (frames = 0; frames < BUSY_TIMEOUT_FRAMES && FIGHTER_BUSY(fighter); frames++)
        StepBusyFighter(fighter);
}

static void PutOnCurrentLevel(Player *player, float floor)
{
    GameObject *level_object;

    if (!player->body || !player->fighter)
        return;
    BODY_FLOOR(player->body) = floor;
    level_object = StillValid(FIGHTER_LEVEL_OBJECT(player->fighter));
    if (level_object)
        PutInStageLevel(level_object, player->level_info, floor);
}

#define FAR_DISTANCE_SQUARED    (0.8f * 6.5f)
#define SPAWN_DISTANCE          2.0396078f

static float SquareRoot(float value)
{
    float guess = value > 1.0f ? value : 1.0f;
    int i;
    for (i = 0; i < 20; i++)
        guess = 0.5f * (guess + value / guess);
    return guess;
}

static void KeepNearPlayer(Vector3 *spawn, Vector3 *player);

static Vector3 death_position, death_facing, spawn_position, spawn_facing;

void Endurance_SaveDeathSpot(Player *loser, Player *player)
{
    if (!loser->body || !player->body)
        return;
    death_position = *BODY_POSITION(loser->body);
    death_facing = *BODY_FACING(loser->body);
    spawn_position = death_position;
    spawn_facing = death_facing;
    KeepNearPlayer(&spawn_position, BODY_POSITION(player->body));
}

static void KeepNearPlayer(Vector3 *spawn, Vector3 *player)
{
    float dx = spawn->x - player->x, dy = spawn->y - player->y, dz = spawn->z - player->z;
    float scale;

    if (dx * dx + dz * dz <= FAR_DISTANCE_SQUARED)
        return;
    scale = SPAWN_DISTANCE / SquareRoot(dx * dx + dy * dy + dz * dz);
    spawn->x = player->x + dx * scale;
    spawn->y = player->y + dy * scale;
    spawn->z = player->z + dz * scale;
}

static void PlaceOnSpot(Player *player, Vector3 *position, Vector3 *facing)
{
    if (!player->body)
        return;
    *BODY_POSITION(player->body) = *position;
    *BODY_FACING(player->body) = *facing;
}

static void SetFightingFlag(int on)
{
    Player *players[2] = { PLAYER_1, PLAYER_2 };
    int i;
    for (i = 0; i < 2; i++) {
        if (!players[i]->body)
            continue;
        if (on)
            BODY_FLAGS(players[i]->body, 1) |= 0x08;
        else
            BODY_FLAGS(players[i]->body, 1) &= ~0x08;
    }
}

#define SETTLE_TIMEOUT_FRAMES   200

static void WaitUntilBothSettled(void)
{
    int end = FRAME_COUNTER + SETTLE_TIMEOUT_FRAMES;
    while (FRAME_COUNTER < end) {
        if (Endurance_DropInFinished && Endurance_PlayerReady)
            return;
        if ((FRAME_COUNTER & 3) == 0)
            Trace(TRACE_WAITING);
        WaitFrames(1.0f);
    }
}

static int last_win_by_death_trap;

#define HIDE_HUDS_PROCESS       0x7E05
#define HIDE_HUDS_PRIORITY      32

static void HideHudsProcess(void)
{
    for (;;) {
        Hud_RemoveSide(0);
        Hud_RemoveSide(1);
        WaitFrames(1.0f);
    }
}

static int huds_hidden;

void Endurance_NewFighterHud(int hud_info, int side)
{
    if (!huds_hidden)
        Hud_RestoreSide(hud_info, side);
}

static void StartHidingHuds(void)
{
    huds_hidden = 1;
    if (!FindProcess(HIDE_HUDS_PROCESS))
        CreateProcess(HIDE_HUDS_PROCESS, HIDE_HUDS_PRIORITY, HideHudsProcess, 0, 0);
}

static int round_already_restarted;

#define FIGHT_LINE_LAST_P1      ((float *)0x0069F110)
#define FIGHT_LINE_LAST_P2      ((float *)0x0069F120)
#define FIGHT_LINE_X            (*(float *)0x0069F158)
#define FIGHT_LINE_Z            (*(float *)0x0069F160)

static void SeedLast(float *last, void *body)
{
    Vector3 *p;
    if (!body)
        return;
    p = BODY_POSITION(body);
    last[0] = p->x;
    last[1] = p->y;
    last[2] = p->z;
    last[3] = p->z * FIGHT_LINE_Z + p->x * FIGHT_LINE_X;
}

static void SeedFightLine(void)
{
    SeedLast(FIGHT_LINE_LAST_P1, PLAYER_1->body);
    SeedLast(FIGHT_LINE_LAST_P2, PLAYER_2->body);
}

static void KeepHidden(Player *player)
{
    if (player->fighter && player->body && !BODY_IS_HIDDEN(player->body))
        HideFighter(player->fighter, 1);
}

static void RestartRoundForEndurance(Player *player, Player *cpu)
{
    float floor = STAGE_FLOOR_HEIGHT;

    if (cpu->body)
        BODY_POSITION(cpu->body)->y = floor;
    if (player->body) {
        BODY_POSITION(player->body)->y = floor;
        UpdateBody(player->body);
        UpdateBodyPose(player->body);
        UpdateBodyCollision(player->body);
    }
    if (cpu->body) {
        BODY_FLAGS(cpu->body, 2) &= ~0x40;
        SetFighterPosition(cpu->body, &death_position, &death_facing);
    }

    ResetFightCamera();
    HideFighter(cpu->fighter, 1);
    WaitFrames(1.0f);

    ResetSide(0);
    ResetSide(1);
    ResetRoundEffects();
    if (!FindProcess(0x1003)) {
        FinishRoundSetup();
        SeedFightLine();
    }
    Endurance_RestoreHeldTimer();
    KeepHidden(cpu);

    if (PLAYER_1->fighter)
        FIGHTER_FLAGS_1C(PLAYER_1->fighter) &= ~0x20;
    if (PLAYER_2->fighter)
        FIGHTER_FLAGS_1C(PLAYER_2->fighter) &= ~0x20;
    if (PLAYER_1->body)
        BODY_FLAGS(PLAYER_1->body, 3) &= ~0x02;
    if (PLAYER_2->body)
        BODY_FLAGS(PLAYER_2->body, 3) &= ~0x02;
}

#define NAME_HOLD_AFTER_DROP_IN 30
#define OUT_OF_SIGHT_HEIGHT     100.0f

#define KEEP_AWAY_PROCESS       0x7E03
#define KEEP_AWAY_PRIORITY      32

static Player *volatile keep_away_player;
static void *volatile keep_away_old_body;

static void KeepAway(Player *player)
{
    void *body = player ? player->body : 0;
    Vector3 away;

    if (!body || body == keep_away_old_body)
        return;
    away = *BODY_POSITION(body);
    if (away.y >= STAGE_FLOOR_HEIGHT + OUT_OF_SIGHT_HEIGHT)
        return;
    away.y = STAGE_FLOOR_HEIGHT + OUT_OF_SIGHT_HEIGHT;
    SetFighterPosition(body, &away, BODY_FACING(body));
}

static void KeepAwayProcess(void)
{
    for (;;) {
        if (keep_away_player)
            KeepAway(keep_away_player);
        WaitFrames(1.0f);
    }
}

static void StartKeepingAway(Player *player)
{
    keep_away_old_body = player->body;
    keep_away_player = player;
    if (!FindProcess(KEEP_AWAY_PROCESS))
        CreateProcess(KEEP_AWAY_PROCESS, KEEP_AWAY_PRIORITY, KeepAwayProcess, 0, 0);
}

static void StopKeepingAway(void)
{
    keep_away_player = 0;
    KillProcesses(KEEP_AWAY_PROCESS);
}

static void BringInNextOpponent(void)
{
    Player *player = endurance_run.player;
    Player *cpu = endurance_run.cpu;
    int side = cpu->side;
    int killed_by_stage = (GAME_FLAGS_0 & STAGE_KILL_FLAG) != 0;

    last_win_by_death_trap = killed_by_stage;

    endurance_run.opponents_defeated++;
    endurance_run.current_opponent++;
    round_already_restarted = 0;

    Trace_Start();
    Trace(TRACE_SWAP_START);
    Endurance_HoldTimer();
    SetFightingFlag(0);
    WaitUntilNotBusy(FighterOf(player));

    if (!killed_by_stage)
        SetCameraMode(0, DO_NOTHING, 1);

    KillProcesses(0x1003);
    if (killed_by_stage) {
        SetFadeState(0x14, FADE_SCREEN_ONLY);
        StartHidingHuds();
    }
    KillProcesses(0x501B);
    KillProcesses(0x6014);
    DeleteBothFightersObjects();
    KillProcesses(0x2026);
    Hud_RemoveSide(side);
    ResetSide(side);
    ResetRoundEffects();
    ClearRoundLeftovers();
    DeleteBothFightersObjects();
    Endurance_RestoreHeldTimer();
    Trace(TRACE_OLD_REMOVED);

    ForgetOpponent(FighterOf(player), player->body);
    FreeSideFighter(side);
    SetCameraTarget(FIGHTER_CAMERA_SIDE(player->fighter), BODY_POSITION(player->body));
    SetCameraTarget(side, &death_position);

    PlaySound(SOUND_NEXT_OPPONENT);
    cpu->character = endurance_run.opponents[endurance_run.current_opponent];
    if (endurance_run.current_opponent == ENDURANCE_TOTAL_OPPONENTS - 1)
        GAME_FLAGS_1 |= GAME_BEATEN_FLAG;
    cpu->costume = 0;
    Restored_DressCpu((char *)cpu, Ladder_LookRoll());
    cpu->round_wins = 0;
    FixMatchingCostumes(player);

    StartKeepingAway(cpu);
    CreateSideFighter(side, cpu);
    HideFighter(cpu->fighter, 1);
    Endurance_HiddenFighter = cpu->fighter;
    KeepAway(cpu);
    Trace(TRACE_NEW_CREATED);
    KillProcesses(0x1003);
    LoadFileGroup(FIGHT_FILE_GROUP);
    WaitForFileLoads();
    Trace(TRACE_FILES_LOADED);
    ReplaceNameLabel(cpu);

    if (cpu->process)
        SetProcessFunction(cpu->process, FIGHTER_STARTUP);
    StopKeepingAway();
    if (!killed_by_stage) {
        int frames;
        PlaceOnSpot(cpu, &spawn_position, &spawn_facing);
        for (frames = 0; frames < WIN_POSE_TIMEOUT && player->fighter &&
                         FIGHTER_STATE(player->fighter) != STATE_WIN_POSE; frames++) {
            KeepHidden(cpu);
            WaitFrames(1.0f);
        }
    }
    KeepHidden(cpu);
    WaitUntilNotBusy(FighterOf(player));
    KeepHidden(cpu);
    LinkFighters(player, cpu);
    Trace(TRACE_LINKED);

    PutOnCurrentLevel(cpu, STAGE_FLOOR_HEIGHT);
    KeepHidden(cpu);
    Trace(TRACE_ON_LEVEL);

    cpu->health = cpu->max_health;
    TestOpponentHealth(cpu);

    if (killed_by_stage) {
        Endurance_HiddenFighter = 0;
        SetFightingFlag(1);
        return;
    }

    Endurance_StartDropIn(player, cpu);
    Trace(TRACE_DROP_IN_STARTED);
    RestartRoundForEndurance(player, cpu);
    round_already_restarted = 1;
    Endurance_DropInMayShow = 1;
    Trace(TRACE_ROUND_RESTARTED);

    Endurance_ShowName(cpu, 40, NAME_HOLD_AFTER_DROP_IN);

    GAME_FLAGS_0 &= ~ROUND_OVER_FLAG;
    Trace(TRACE_ROUND_OVER_CLEARED);
    WaitUntilBothSettled();
    SetFightingFlag(1);
    Trace(TRACE_SWAP_END);
}

void Endurance_RestartRound(int quick)
{
    if (InEndurance() && round_already_restarted) {
        round_already_restarted = 0;
        return;
    }
    Fight_RestartRound(quick);
    if (huds_hidden) {
        Fighter *mine = FighterOf(endurance_run.player), *theirs = FighterOf(endurance_run.cpu);
        huds_hidden = 0;
        KillProcesses(HIDE_HUDS_PROCESS);
        if (mine)
            Hud_RestoreSide(FIGHTER_HUD_INFO(mine), FIGHTER_CAMERA_SIDE(mine));
        if (theirs)
            Hud_RestoreSide(FIGHTER_HUD_INFO(theirs), FIGHTER_CAMERA_SIDE(theirs));
    }
}

void Endurance_AfterRoundWon(void)
{
    if (!InEndurance()) {
        Fight_ShowWinnerAndFatality();
        return;
    }
    if (impossible_round_only) {
        impossible_round_only = 0;
        Endurance_ImpossibleWins++;
        Endurance_HoldTimer();
        Fight_ShowWinnerAndFatality();
        return;
    }
    Endurance_ImpossibleWins = 0;

    if (!Endurance_WinSequence()) {
        Fight_ShowWinnerAndFatality();
        return;
    }
    if (match_won_after_win) {
        match_won_after_win = 0;
        MarkMatchWon();
        return;
    }
    if (!(GAME_FLAGS_1 & MATCH_OVER_FLAG))
        BringInNextOpponent();
}

void Endurance_StartRound(void)
{
    Player *player = endurance_run.player;
    float health;
    int seconds = ROUND_TIMER, frames = ROUND_TIMER_FRAMES, timer_off = ROUND_TIMER_OFF;

    if (!InEndurance()) {
        Endurance_HiddenFighter = 0;
        Endurance_ReleaseTimer();
        Fight_RoundStart();
        if (PLAYER_1->join_state == 0)
            TestOpponentHealth(PLAYER_1);
        if (PLAYER_2->join_state == 0)
            TestOpponentHealth(PLAYER_2);
        return;
    }

    Endurance_EndLoadTitle();
    if (GetMasterVolume() < MASTER_VOLUME_LEVEL)
        SetMasterVolume(MASTER_VOLUME_LEVEL);
    health = player->health;
    Fight_RoundStart();
    TestOpponentHealth(endurance_run.cpu);
    Endurance_KeepTimer(seconds, frames, timer_off);
    Trace(TRACE_ROUND_START);
    if (endurance_run.current_opponent == 0 && Endurance_ImpossibleWins == 0) {
        Endurance_LoadArt();
        Endurance_StartTitleCard();
        return;
    }

    if (health > 0.0f && !Endurance_ImpossibleRun())
        player->health = health;

    if (ROUND_NUMBER > 2 && !(Endurance_ImpossibleRun() && Endurance_ImpossibleWins > 0))
        ROUND_NUMBER = 2;
}

#define NORMAL_ROUND_PAUSE      90.0f
#define AFTER_DROP_IN_PAUSE     1.0f

unsigned int Endurance_RoundStartPause(void)
{
    union { float f; unsigned int bits; } pause;

    pause.f = NORMAL_ROUND_PAUSE;
    if (InEndurance() && endurance_run.current_opponent > 0 && !last_win_by_death_trap)
        pause.f = AFTER_DROP_IN_PAUSE;
    return pause.bits;
}

#define BANNER_ZOOM_FRAMES      30
#define BANNER_HOLD_FRAMES      40
#define FIGHT_VOICE_DELAY       30

static void CentreSprite(GameObject *sprite)
{
    char *image = SPRITE_IMAGE(sprite);
    SPRITE_X(sprite) = (int)(SCREEN_WIDTH / 2 - (IMAGE_WIDTH(image) / 2) * SPRITE_SCALE_X(sprite));
    SPRITE_Y(sprite) = (int)(SCREEN_HEIGHT / 2 - (IMAGE_HEIGHT(image) / 2) * SPRITE_SCALE_Y(sprite)) + 20;
}

static void ShowFightOnlyBanner(void)
{
    GameObject *fight = CreateSprite(BANNER_SPRITE_GROUP, BANNER_SPRITE_ID, FIGHT_SPRITE_NAME, 0, BANNER_SPRITE_LAYER);
    char *image;
    int frame;

    if (!fight)
        return;

    SPRITE_SCALE_X(fight) = 0.0f;
    SPRITE_SCALE_Y(fight) = 0.0f;
    CentreSprite(fight);
    SPRITE_FLAGS(fight) |= 0x10;

    PlayAnnouncerAfter(ANNOUNCER_FIGHT, FIGHT_VOICE_DELAY);

    for (frame = 0; frame < BANNER_ZOOM_FRAMES; frame++) {
        SPRITE_SCALE_X(fight) += 1.0f / BANNER_ZOOM_FRAMES;
        SPRITE_SCALE_Y(fight) += 1.0f / BANNER_ZOOM_FRAMES;
        CentreSprite(fight);
        Trace(TRACE_BANNER_FRAME);
        WaitFrames(1.0f);
    }

    image = SPRITE_IMAGE(fight);
    IMAGE_FINAL_SCALE_X(image) = 1.0f;
    IMAGE_FINAL_SCALE_Y(image) = 1.0f;
    for (frame = 0; frame < BANNER_HOLD_FRAMES; frame++) {
        Trace(TRACE_BANNER_FRAME);
        WaitFrames(1.0f);
    }

    if (fight->id)
        DestroyObject(fight);
}

void Endurance_ShowFightBanner(void)
{
    if (!InEndurance()) {
        Hud_ShowFightBanner();
        return;
    }
    if (Endurance_ImpossibleRun() && Endurance_ImpossibleWins > 0) {
        ROUND_NUMBER = Endurance_ImpossibleWins + 1;
        Hud_ShowFightBanner();
        return;
    }
    Endurance_LoadArt();
    if (endurance_run.current_opponent == 0) {
        if (Endurance_FinishTitleCard())
            Endurance_ShowName(endurance_run.cpu, 20, 60);
        else
            Endurance_ShowTitleCard(endurance_run.cpu);
    }
    else if (endurance_run.current_opponent >= ENDURANCE_RANDOM_OPPONENTS)
        Endurance_ShowName(endurance_run.cpu, 40, 60);
    else if (last_win_by_death_trap) {
        if (Endurance_RejuvenateAtRoundStart()) {
            WaitFrames(80.0f);
            StartStageMusic();
        }
        Endurance_ShowName(endurance_run.cpu, 20, 60);
    }
    ShowFightOnlyBanner();
}
