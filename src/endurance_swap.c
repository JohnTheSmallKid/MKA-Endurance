/*
 * Bringing in the next opponent without leaving the fight.
 *
 * Every opponent is one round. When you win it, the loser gets removed and
 * the next one gets created on the same side, and you keep your health.
 * Blaze is the only one that needs a whole new fight (different stage).
 *
 * From the Wii (mk7.dol):
 *   0x80194560  end of round, Endurance branches   -> Endurance_IsMatchWon()
 *                                                     Endurance_AfterRoundWon()
 *   0x802533E8  swap in the next opponent          -> BringInNextOpponent()
 *   0x800D3AC8 / 0x800D3C88  replace name label    -> ReplaceNameLabel()
 *   0x80191D70  fight loop, keep the player's health -> Endurance_StartRound()
 *
 *   0x801950CC  round restart, Endurance branch    -> RestartRoundForEndurance()
 *   0x80199E00  FIGHT! only banner                 -> ShowFightOnlyBanner()
 *
 * The win itself (explosion, blast back) is in endurance_win.c.
 */

#include "game.h"
#include "endurance.h"

/* player's state during their Endurance win pose (the "endurance_victory"
 * script sets it). The swap waits for it, up to this long. */
#define STATE_WIN_POSE          0x4253
#define WIN_POSE_TIMEOUT        600

/* max frames to wait for the new fighter to finish starting up */
#define STARTUP_TIMEOUT_FRAMES  300
/* max frames to wait for the player to finish whatever move they're in */
#define BUSY_TIMEOUT_FRAMES     120
/* plays when the next opponent gets made (Wii 0x80253598, its sound 0x9198B) */
#define SOUND_NEXT_OPPONENT     ENDURANCE_SOUND(0x9198B)

static int InEndurance(void)
{
    return GetGameMode() == GAME_MODE_ENDURANCE;
}

/* Test build (make TEST=1). Every opponent spawns with barely any health so
 * you can get to Blaze and his ending in a few hits. Arcade too, for
 * getting through the ladder to an ending. */
static void TestOpponentHealth(Player *cpu)
{
#ifdef ENDURANCE_TEST
    cpu->health = cpu->max_health * 0.02f;
#else
    (void)cpu;
#endif
}

/*
 * End of round, "did the round winner win the match?"
 * (0x00167348 used to just compare round_wins to rounds_needed).
 *
 * In Endurance every opponent is one round, and the match (this fight) is
 * only over when you lose, or you beat the last random opponent (then Blaze
 * is fought on his own stage), or you beat Blaze. Wii 0x80194698-0x80194714.
 */
/* set when the round you just won ends the match, gets marked after the win sequence */
static int match_won_after_win;
/* Impossible, you won the round but this opponent isn't done yet */
static int impossible_round_only;

int Endurance_IsMatchWon(Player *winner, int rounds_needed)
{
    if (!InEndurance())
        return winner->round_wins >= rounds_needed;

    /* Impossible is 3 rounds an opponent, first 2 end like a normal round */
    impossible_round_only = winner == endurance_run.player && Endurance_ImpossibleRoundsLeft();
    if (impossible_round_only) {
        /* game just gave a skull for this round (0x00167300). Skulls are
         * opponents beaten so take it back until the 3rd win */
        winner->round_wins--;
        match_won_after_win = 0;
        return 0;
    }

    if (winner == endurance_run.player && endurance_run.current_opponent >= ENDURANCE_RANDOM_OPPONENTS) {
        /* Beat Blaze, so use the game's normal end of match with his boss
         * death. The fight loop only plays your arcade ending if the "game
         * beaten" flag is set (0x0016A2F0). It gets set when Blaze loads but
         * something clears it again by now, so set it right here before
         * the loop checks. */
        match_won_after_win = 0;
        GAME_FLAGS_1 |= GAME_BEATEN_FLAG;
        return 1;
    }

    /* CPU won (run over) or you beat the last random opponent (Blaze
     * is next on his own stage). Either way the match is over, but don't
     * mark it yet. The Wii only marks it at the end of its win sequence
     * (0x801973B8). Marking it now makes the game start "FINISH HIM"
     * (0x00168F60) and put the loser in the dizzy state instead of
     * blowing them up. */
    match_won_after_win = (winner != endurance_run.player) ||
                                endurance_run.current_opponent >= ENDURANCE_RANDOM_OPPONENTS - 1;
    return 0;
}

/*
 * Same thing Fight_EndOfRound does when the round winner won the match
 * (0x00167358-0x00167398), just done after the win sequence.
 */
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

/* fighter in a player slot, 0 if it's gone */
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

/* Wii 0x801AA6C4 */
static void ClearRoundLeftovers(void)
{
    KillProcesses(0x2026);
    if (PLAYER_1->fighter)
        FIGHTER_FIELD_CAC(PLAYER_1->fighter) = 0;
    if (PLAYER_2->fighter)
        FIGHTER_FIELD_CAC(PLAYER_2->fighter) = 0;
}

/*
 * Puts the new opponent's name under their life bar.
 * Wii 0x800D3AC8 (right side) / 0x800D3C88 (left side). The label gets
 * made the same way the HUD makes it at fight start (0x00198B44).
 */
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
        name = CHARACTER_NAMES[player->character * CHARACTER_NAMES_STRIDE];

    if (player->side == 0)
        new_label = CreateTextLeft(NAME_LABEL_ID, NAME_LABEL_FONT, name, x, NAME_LABEL_Y, NAME_LABEL_LAYER);
    else
        new_label = CreateTextRight(NAME_LABEL_ID, NAME_LABEL_FONT, name, SCREEN_WIDTH - x, NAME_LABEL_Y, NAME_LABEL_LAYER);

    if (new_label) {
        GameObject *other = StillValid(player->side == 0 ? PLAYER_2_NAME_LABEL : PLAYER_1_NAME_LABEL);
        *((unsigned char *)new_label + 12) &= ~1;      /* same as the HUD */
        /* The HUD makes its labels low and slides them up into the life bars
         * (0x00196D60, text field +0x2C), so a new label has to go where the
         * slide left the other one. The Wii (0x800D3AC8) does the same thing,
         * adds the slide to the new label if the HUD's already in place. */
        if (other)
            TEXT_Y(new_label) = TEXT_Y(other);
        label->object = new_label;
        label->id = new_label->id;
    }
}

/* Is the fighter's process still in startup? It switches to player
 * control or the AI once it's done. */
static int StillStartingUp(Player *player)
{
    if (!player->process)
        return 0;
    return PROCESS_FUNCTION(player->process) == FIGHTER_STARTUP;
}

/* The new fighter's startup links it to the player, but the player's links
 * still point at the old opponent, so point them at the new one. */
/* Unhook your fighter from the opponent that's about to be freed. */
static void ForgetOpponent(Fighter *fighter, void *own_body)
{
    if (!fighter)
        return;
    fighter->opponent_process = 0;
    fighter->opponent_process_id = 0;
    fighter->opponent = 0;
    /* not 0: with no body its head process (0x6004) returns -1 and quits,
     * and the head stays stuck looking at the death spot in every win pose
     * after. Its own body's safe to read until LinkFighters puts the new one in */
    fighter->opponent_body = own_body;
}

static void LinkFighters(Player *player, Player *cpu)
{
    Fighter *player_fighter = FighterOf(player);
    Fighter *new_fighter = FighterOf(cpu);
    int frames;

    /* Wait for the whole startup, not just the link. After linking it still
     * runs the character's own startup (Sindel's hair, other people's
     * cloth...) and starting the drop-in before that cuts it off. */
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

/*
 * A fighter created after the stage moved to another level has to be put on
 * that level, same as the game does for both fighters on a level change
 * (0x00149630). Wii 0x8012E618 does this for the new opponent.
 */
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

/*
 * The Wii (0x80252248) doesn't use the death spot as is. If the loser ended up
 * far from you (knocked off a level, out of the arena...) the new one comes
 * in at a set distance from you in that direction instead, so they can't
 * land outside the stage.
 */
#define FAR_DISTANCE_SQUARED    (0.8f * 6.5f)          /* Wii: 0.8 * 6.5 */
#define SPAWN_DISTANCE          2.0396078f             /* Wii: 0.8 * sqrt(6.5) */

static float SquareRoot(float value)
{
    float guess = value > 1.0f ? value : 1.0f;
    int i;
    for (i = 0; i < 20; i++)
        guess = 0.5f * (guess + value / guess);
    return guess;
}

static void KeepNearPlayer(Vector3 *spawn, Vector3 *player);

/*
 * Where the loser was when the win sequence started (called from
 * endurance_win.c, like the Wii's 0x80252248 and 0x80122B80):
 *  - death_position: exactly there (Wii 0x8056FF30). The new opponent gets put
 *    there at the round restart and drops in from above it.
 *  - spawn_position: same thing but pulled in close to you if it was far
 *    (Wii 0x805C6558). The new fighter gets created there first.
 */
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

    /* "far" only counts along the ground like the Wii, so someone knocked
     * down to a lower floor right below you isn't far */
    if (dx * dx + dz * dz <= FAR_DISTANCE_SQUARED)
        return;
    scale = SPAWN_DISTANCE / SquareRoot(dx * dx + dy * dy + dz * dz);
    spawn->x = player->x + dx * scale;
    spawn->y = player->y + dy * scale;
    spawn->z = player->z + dz * scale;
}

/*
 * Puts the new (hidden) fighter on the spot by writing the position
 * directly like the Wii does (0x802536BC). Not SetFighterPosition, because
 * that also tells the fight camera and the "fight line" that keeps both
 * fighters lined up (0x0019E190).
 */
static void PlaceOnSpot(Player *player, Vector3 *position, Vector3 *facing)
{
    if (!player->body)
        return;
    *BODY_POSITION(player->body) = *position;
    *BODY_FACING(player->body) = *facing;
}

/* Body flag the game clears while a round is over and sets when one starts
 * (byte +0xD bit 0x08, Wii 0x00100000). The swap does the same around it. */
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

/*
 * Waits until both fighters are ready (drop-in and the player's wait are
 * done, both in stance with room), 200 frames max and then it just goes.
 * Wii 0x80253320 waits for "state 0", but on PS2 neither process ever sets
 * that (they hand the fighter right back to fighting), so it always sat the
 * full 200 frames before FIGHT!. Each process just says when it's done
 * instead.
 */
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

/* did the last opponent die to the stage? (no drop-in, so the name shows
 * at round start instead) */
static int last_win_by_death_trap;

/* After a death trap the screen's black from the fade to the round restart,
 * but the style names draw over the fade box, and the new opponent's HUD
 * comes up partway through their loading. So both sides' HUD is kept down
 * every frame until the restart, which puts both back at once as it fades
 * in, like the Wii's fade. */
#define HIDE_HUDS_PROCESS       0x7E05      /* game never uses this id */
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

/* A fighter puts its HUD up when it's made (0x00131D00) and when it's reset
 * (0x002008D0, the restart does that), both come through here. During a
 * death trap swap they wait for Endurance_RestartRound instead, otherwise
 * they flash on the black screen for a frame. */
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

/* set when BringInNextOpponent already restarted the round itself
 * (see Endurance_RestartRound) */
static int round_already_restarted;

/*
 * The Wii's round restart in Endurance (0x801950CC-0x801951C8, with
 * 0x80253908). No walk in intros since those would cut the drop-in short.
 * Puts both fighters on the floor, the new one back on its spot (hidden
 * until the drop-in shows it), and resets what a new round needs.
 */
/*
 * The fight line process (0x0019E220) moves each fighter from where they
 * were last frame to where they are now, stopping at stage walls. When
 * FinishRoundSetup (0x0019E0A0) starts it, "last frame" is (0,0,0), the
 * middle of the stage on the top level. So on the first frame it dragged
 * both fighters from there to their spot and into the first wall in the
 * way (edge of Meteor Storm, or the top level's wall when you're on a lower
 * level). The Wii's FinishRoundSetup (0x8016E918) starts it from where each
 * fighter actually is so nothing moves. Same thing here.
 */
#define FIGHT_LINE_LAST_P1      ((float *)0x0069F110)   /* x, y, z, along the line */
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

/*
 * The new opponent stays hidden until the drop-in shows them in the air.
 * The game's own stuff during the swap (the fighter's startup process, the
 * side reset, the round setup) shows the fighter again, and then for a few
 * frames they stand at their spot in a T-pose. So they get hidden again after
 * each of those and every frame the swap waits.
 */
static void KeepHidden(Player *player)
{
    if (player->fighter && player->body && !BODY_IS_HIDDEN(player->body))
        HideFighter(player->fighter, 1);
}

static void RestartRoundForEndurance(Player *player, Player *cpu)
{
    float floor = STAGE_FLOOR_HEIGHT;           /* Wii: the stage's floor (0x8056E0CC) */

    if (cpu->body)
        BODY_POSITION(cpu->body)->y = floor;
    if (player->body) {
        BODY_POSITION(player->body)->y = floor;
        UpdateBody(player->body);
        UpdateBodyPose(player->body);
        UpdateBodyCollision(player->body);
    }
    /* Wii 0x80253908, new opponent goes where the loser was */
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
    Endurance_RestoreHeldTimer();       /* round setup puts the round start time back */
    KeepHidden(cpu);       /* round setup might have shown them again */

    if (PLAYER_1->fighter)
        FIGHTER_FLAGS_1C(PLAYER_1->fighter) &= ~0x20;
    if (PLAYER_2->fighter)
        FIGHTER_FLAGS_1C(PLAYER_2->fighter) &= ~0x20;
    if (PLAYER_1->body)
        BODY_FLAGS(PLAYER_1->body, 3) &= ~0x02;
    if (PLAYER_2->body)
        BODY_FLAGS(PLAYER_2->body, 3) &= ~0x02;
}

/*
 * Removes the loser and creates the next opponent in their place.
 * Port of Wii 0x802533E8 (plus the parts of the win sequence 0x801973B8 it
 * depends on), same order.
 *
 * Two cases, same as the Wii:
 *  - normal win: new opponent drops in from above where the loser fell
 *    (endurance_drop_in.c) and the round restarts without intros
 *  - stage kill (death trap, flag set by 0x00182C90): screen fades and the
 *    game's own round restart puts both fighters back at the stage's start
 *    positions
 */
#define NAME_HOLD_AFTER_DROP_IN 30
#define OUT_OF_SIGHT_HEIGHT     100.0f  /* above the stage floor while loading (fighters are ~2 tall) */

/* ---- keeping the new opponent out of sight while they get created ------ */

#define KEEP_AWAY_PROCESS       0x7E03      /* game never uses this id */
#define KEEP_AWAY_PRIORITY      32

static Player *volatile keep_away_player;
/* (FreeSideFighter already zeroed the player's body at 0x0013470C, so any
 * body that shows up is the new one. This is just in case one's left over) */
static void *volatile keep_away_old_body;

/* Way up above the stage out of the camera. Not below it, that could count
 * as falling in a pit (death trap). */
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
    keep_away_old_body = player->body;      /* until the new one replaces it */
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
    Endurance_HoldTimer();              /* clock stays on the real time until FIGHT! */
    SetFightingFlag(0);
    WaitUntilNotBusy(FighterOf(player));

    /* freeze the camera until the new opponent lands */
    if (!killed_by_stage)
        SetCameraMode(0, DO_NOTHING, 1);

    /* clean up what's left of the last round */
    KillProcesses(0x1003);
    /* screen only. With the sound flag the fade also turns the master
     * volume down (0x00183D50) and nothing here ever turns it back up,
     * that's what was killing the volume after death traps */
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

    /* out with the old, in with the new. Your fighter still points at the
     * one being freed, and its 0x6004 process reads that body every frame
     * (0x00138680). After a death trap it ends up reading the freed body's
     * model (+0x50, zeroed) +0x40, which is address 0x40: a crash on a real
     * PS2/PS3, PCSX2 just reads it. So unhook it first, LinkFighters points
     * it at the new one. */
    ForgetOpponent(FighterOf(player), player->body);
    FreeSideFighter(side);
    SetCameraTarget(FIGHTER_CAMERA_SIDE(player->fighter), BODY_POSITION(player->body));
    SetCameraTarget(side, &death_position);

    PlaySound(SOUND_NEXT_OPPONENT);
    cpu->character = endurance_run.opponents[endurance_run.current_opponent];
    /* Last opponent (Blaze). Beating him plays your arcade ending like the
     * Wii, the fight loop does that when the "game beaten" flag is set
     * (0x0016A2F0). Endurance_LoadCurrentOpponent sets it too, but every
     * opponent after the first comes through here instead. */
    if (endurance_run.current_opponent == ENDURANCE_TOTAL_OPPONENTS - 1)
        GAME_FLAGS_1 |= GAME_BEATEN_FLAG;
    cpu->costume = 0;
    cpu->round_wins = 0;
    FixMatchingCostumes(player);

    /* Created hidden (the Wii's 3rd create argument does this, the drop-in
     * shows them). Problem is CreateSideFighter loads the fighter's files
     * itself (~145 frames on PCSX2) and the fighter already exists for most
     * of that, drawn at its default spot up in the air in a T-pose no matter
     * what the hidden flag says. So a separate process keeps
     * them out of sight every frame until it returns. */
    StartKeepingAway(cpu);
    CreateSideFighter(side, cpu);
    HideFighter(cpu->fighter, 1);
    Endurance_HiddenFighter = cpu->fighter;   /* nothing can show them until the drop-in */
    KeepAway(cpu);
    Trace(TRACE_NEW_CREATED);
    KillProcesses(0x1003);
    LoadFileGroup(FIGHT_FILE_GROUP);
    WaitForFileLoads();
    Trace(TRACE_FILES_LOADED);
    ReplaceNameLabel(cpu);

    /* same startup the fight start gives both fighters */
    if (cpu->process)
        SetProcessFunction(cpu->process, FIGHTER_STARTUP);
    StopKeepingAway();                  /* placed by hand from here */
    if (!killed_by_stage) {
        /* Wii 0x802536BC. Put them on the (pulled in) spot, then wait for
         * the player to hit their win pose (state 0x4253) and finish */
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

    /* put them on the stage's current level like a level change would
     * (the Wii does this after the link, 0x8012E618 with the stage floor) */
    PutOnCurrentLevel(cpu, STAGE_FLOOR_HEIGHT);
    KeepHidden(cpu);
    Trace(TRACE_ON_LEVEL);

    cpu->health = cpu->max_health;
    TestOpponentHealth(cpu);

    if (killed_by_stage) {
        Endurance_HiddenFighter = 0;    /* no drop-in, the game's round restart shows them */
        SetFightingFlag(1);
        return;     /* Fight_EndOfRound's round restart resets the positions */
    }

    /* drop in from above the spot while the player waits in stance */
    Endurance_StartDropIn(player, cpu);
    Trace(TRACE_DROP_IN_STARTED);
    RestartRoundForEndurance(player, cpu);
    round_already_restarted = 1;
    Endurance_DropInMayShow = 1;        /* ok for the drop-in to show them now */
    Trace(TRACE_ROUND_RESTARTED);

    /* their name + announcer as they drop in (Wii 0x80253898 waits 40,
     * holds 60). Held shorter here so FIGHT! comes sooner once they're
     * in stance. */
    Endurance_ShowName(cpu, 40, NAME_HOLD_AFTER_DROP_IN);

    /* round's not over anymore, player can move once settled */
    GAME_FLAGS_0 &= ~ROUND_OVER_FLAG;
    Trace(TRACE_ROUND_OVER_CLEARED);
    WaitUntilBothSettled();
    SetFightingFlag(1);
    Trace(TRACE_SWAP_END);
}

/*
 * Fight_EndOfRound's round restart (0x00167B78). After a normal Endurance
 * win the swap already did it the Wii way, otherwise use the game's.
 */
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

/*
 * End of round, replaces "show the winner (and wait for a fatality)" at
 * 0x001674C0. In Endurance while the run's still going, the next opponent
 * comes in instead (Wii 0x80194894-0x801948AC).
 */
void Endurance_AfterRoundWon(void)
{
    if (!InEndurance()) {
        Fight_ShowWinnerAndFatality();
        return;
    }
    if (impossible_round_only) {
        /* same opponent again, so the game's normal win pose and round restart.
         * That restart puts the clock back to the start too, so freeze it
         * here like a drop-in does and the next round start puts it back */
        impossible_round_only = 0;
        Endurance_ImpossibleWins++;
        Endurance_HoldTimer();
        Fight_ShowWinnerAndFatality();
        return;
    }
    Endurance_ImpossibleWins = 0;

    /* the Wii never shows the normal winner in Endurance, the loser blows
     * up instead (only Blaze keeps his own death) */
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

/*
 * Start of every round (fight loop's call at 0x00169B0C). Round start
 * refills both life bars, but in Endurance you keep yours after the first
 * opponent like on the Wii (0x80191DC4).
 */
void Endurance_StartRound(void)
{
    Player *player = endurance_run.player;
    float health;
    int seconds = ROUND_TIMER, frames = ROUND_TIMER_FRAMES, timer_off = ROUND_TIMER_OFF;

    if (!InEndurance()) {
        Endurance_HiddenFighter = 0;    /* make sure nothing's left over from a run */
        Endurance_ReleaseTimer();
        Fight_RoundStart();
        if (PLAYER_1->join_state == 0)
            TestOpponentHealth(PLAYER_1);
        if (PLAYER_2->join_state == 0)
            TestOpponentHealth(PLAYER_2);
        return;
    }

    Endurance_EndLoadTitle();               /* loading screen's done */
    /* a fade that got cut short (a win, a death trap) can leave the volume down */
    if (GetMasterVolume() < MASTER_VOLUME_LEVEL)
        SetMasterVolume(MASTER_VOLUME_LEVEL);
    health = player->health;
    Fight_RoundStart();
    TestOpponentHealth(endurance_run.cpu);
    Endurance_KeepTimer(seconds, frames, timer_off);    /* counts up, carries over */
    Trace(TRACE_ROUND_START);
    if (endurance_run.current_opponent == 0 && Endurance_ImpossibleWins == 0) {
        Endurance_LoadArt();                /* usually already loaded */
        Endurance_StartTitleCard();
        return;
    }

    /* Impossible starts both of you on full health every round */
    if (health > 0.0f && !Endurance_ImpossibleRun())
        player->health = health;

    /* Endurance never shows ROUND n, but other code looks the round number
     * up in tables made for 1..5, so keep it small to be safe. */
    if (ROUND_NUMBER > 2 && !(Endurance_ImpossibleRun() && Endurance_ImpossibleWins > 0))
        ROUND_NUMBER = 2;
}

/*
 * The pause before the banner in rounds after the first (fight loop's
 * "wait 90 frames" at 0x00169DA4, goes through round_start_pause in
 * hooks.S). Every opponent after the first is round 2 to the game, so this
 * 1.5 sec was getting added on top of the drop-in.
 * After a drop-in the opponent's already in place so it's just 1 frame.
 * After a death trap kill the game's own restart fades the screen back in so the
 * normal pause stays.
 */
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

/* ---- FIGHT! banner ------------------------------------------------------ */

#define BANNER_ZOOM_FRAMES      30
#define BANNER_HOLD_FRAMES      40
#define FIGHT_VOICE_DELAY       30

/* keeps the sprite centered on screen at its current size */
static void CentreSprite(GameObject *sprite)
{
    char *image = SPRITE_IMAGE(sprite);
    SPRITE_X(sprite) = (int)(SCREEN_WIDTH / 2 - (IMAGE_WIDTH(image) / 2) * SPRITE_SCALE_X(sprite));
    SPRITE_Y(sprite) = (int)(SCREEN_HEIGHT / 2 - (IMAGE_HEIGHT(image) / 2) * SPRITE_SCALE_Y(sprite)) + 20;
}

/*
 * Endurance's round start banner, just "FIGHT!" zooming in with the
 * announcer saying "Fight!", no "Round n". Port of Wii 0x80199E00, which
 * the Wii fight loop calls instead of the normal banner in Endurance
 * (0x80192274). Zoom and timing are the same as the FIGHT part of the
 * normal banner.
 */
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

/*
 * Fight loop's banner call (0x00169F0C). Same as the Wii's fight loop: the
 * name (0x80252BC0) only shows here for the first opponent (after the title
 * card), Blaze, and after a death trap (0x801920A0). After a normal win it
 * already showed during the drop-in. Then FIGHT! (0x80199E00).
 */
void Endurance_ShowFightBanner(void)
{
    if (!InEndurance()) {
        Hud_ShowFightBanner();
        return;
    }
    /* Impossible, same opponent again after you won a round. Use the game's
     * own ROUND 2 / ROUND 3 and FIGHT! */
    if (Endurance_ImpossibleRun() && Endurance_ImpossibleWins > 0) {
        ROUND_NUMBER = Endurance_ImpossibleWins + 1;
        Hud_ShowFightBanner();
        return;
    }
    Endurance_LoadArt();
    /* First opponent: the ENDURANCE title card (starts with the round during
     * the intro camera like the Wii, wait for it to finish), then their
     * name, then FIGHT!. If it couldn't start for some reason it shows here. */
    if (endurance_run.current_opponent == 0) {
        if (Endurance_FinishTitleCard())
            Endurance_ShowName(endurance_run.cpu, 20, 60);
        else
            Endurance_ShowTitleCard(endurance_run.cpu);
    }
    else if (endurance_run.current_opponent >= ENDURANCE_RANDOM_OPPONENTS)
        Endurance_ShowName(endurance_run.cpu, 40, 60);
    else if (last_win_by_death_trap) {
        /* no drop-in after a death trap, so Rejuvenate (if due) and the name go here */
        if (Endurance_RejuvenateAtRoundStart()) {
            WaitFrames(80.0f);
            /* Rejuvenate stops the stage music. After a normal win the
             * drop-in's round restart starts it back up, but here the round
             * already started so it'd stay off until the next round. So
             * start it again the same way round start does (0x00129DF0, it
             * stops whatever's playing first so it's safe either way). */
            StartStageMusic();
        }
        Endurance_ShowName(endurance_run.cpu, 20, 60);
    }
    ShowFightOnlyBanner();
}
