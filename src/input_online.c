#ifdef INPUT_ONLINE

#include "game.h"
#include "language.h"
#include "online_menu.h"
#include "rollback.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#define WORD(address)       (*(volatile u32 *)(address))

#define ONLINE_FLAG         0x01
#define SESSION             WORD(0x0064F0DC)
#define LOCAL_SIDE          (*(volatile int *)0x0064C7C0)
#define MODE                (*(volatile int *)0x0064DEA4)
#define FRAME_COUNTER_2     (*(volatile int *)0x0064DEB0)
#define ALTERNATING_COUNTER WORD(0x0064DEEC)
#define ROUNDS_TO_WIN       WORD(0x006B6F80)
#define ROUND_TIME          WORD(0x006B6F84)
#define SeedRandom          ((void (*)(u32))0x0026D8E0)
#define GameRandom          ((u32 (*)(void))0x0026D4A0)
#define MeetingPoint        ((void (*)(int))0x00288CD0)
#define ShowFightBridge     ((void (*)(void))0x001697D0)
#define MakeFighters        ((void (*)(void))0x00136360)
#define UpdatePressed       ((void (*)(void))0x00161E90)
#define CountSeconds        ((void (*)(void))0x001830A0)
#define IsFadeRunning       ((int (*)(void))0x002807B0)
#define IsBetweenScreens    ((int (*)(void))0x0027B310)
#define RunBetweenScreens   ((void (*)(void))0x0027B1D0)
#define RunPadHandlers      ((void (*)(void))0x001637D0)
#define SetFrameLength      ((void (*)(void))0x00210570)
#define RunProcesses        ((void (*)(void))0x0012E4E0)
#define ForgetTextures      ((void (*)(void))0x001C3E00)
#define SendPicture         ((void (*)(void))0x001ADAD0)
#define NOTHING_TO_DRAW     (WORD(0x0064DEC4) || WORD(0x0064E0FC))
#define ResetDetail         ((void (*)(void))0x0013F880)
#define EmptyParticleBuffers ((void (*)(void))0x002E99F0)
#define PoseFighter         ((void (*)(u32 player, int half))0x00126730)
#define FightersToPose      ((int (*)(void))0x001528E0)
#define DRAWING_IS_OFF      (WORD(0x00660080) & 1)
#define POSE_BOTH           WORD(0x0064C194)
#define POSE_BOTH_2         WORD(0x0064C198)
#define POSE_COUNTER        WORD(0x0064DEEC)
#define PAUSED              (WORD(0x00660080) & 0x2000)
#define COUNTER_2_STOPPED   WORD(0x0064DF64)
#define LoadFromDisc        ((void (*)(void))0x00328CE0)
#define BYTE(address)       (*(volatile u8 *)(address))
#define FileIsDone          ((int (*)(u32, void *))0x003271A0)
#define PROCESS_STACK       0xF0
#define DRAWING_READY       WORD(0x0064DED4)
#define DrawFrame           ((void (*)(void))0x00126940)
#define ShowFrame           ((void (*)(void))0x001304F0)
#define MAIN_STACK          (*(volatile u32 *)0x0064DF38)
#define DestroyAllWithId    ((void (*)(int))0x0012EDC0)
#define UpdateTimers        ((void (*)(void))0x0012D930)
#define ReadPads            ((void (*)(void))0x002214D0)
#define PadState            ((int (*)(int port, int slot))0x001195D0)
#define RunNetwork          ((void (*)(void))0x003429E0)
#define SendToOpponent      ((int (*)(int, void *))0x00341BE0)
#define FramesToOpponent    ((float (*)(void))0x00341C10)
#define HandleMessage       ((int (*)(void *, int, void *, int))0x003C2490)
#define OnlineName          ((const char *(*)(int player))0x00342F40)
#define UpperCase           ((char *(*)(char *))0x001E0A18)

#define OPPONENT_PROCESS    0xB001
#define ONLINE_ROUNDS       2
#define RoundWinner         ((int (*)(void))0x00164750)
#define DRAW                3
#define ONLINE_ROUND_TIME   90

#define MOVE_HISTORY        0x0065E5E0
#define MOVE_HISTORY_END    0x0065EF98

typedef struct {
    u32 flags;
    const void *layout;
    Player *owner;
    u32 previous, held, pressed, sticks;
    u32 vibration;
} Pad;
#define PADS                ((volatile Pad *)0x0066024C)
#define PAD_READY           0x02
#define DEFAULT_LAYOUT      0x005BE100
#define LAYOUT_BUTTONS      16
#define BUTTON_START        0x0800
#define DONE_LOADING        BUTTON_START
#define LAST_MEETING_POINT  9
#define NOT_LOADED_FLAG     0x08
#define DRAWING_OFF_FLAG    0x01
#define STICKS_CENTERED     0x7F7F7F7F
#define PLAYER_PORT(player) (*(volatile int *)(player))

#define MESSAGE             0x2002B
#define MESSAGE_EXIT        23
#define MESSAGE_J_EXIT      31
#define LAST_FIGHT_MESSAGE  0x35

#define HISTORY             24
#define LEAST_DELAY         1
#define MOST_GUESSED        5
#define LEAST_GUESSED       2
#define SPARE_FRAMES        2
#define MOST_SKIPPED        2
#define MOST_BEHIND         4
#define LONGEST_LOCK        18
#define EASILY_GUESSED      4
#define SAVE_EVERY          5
#define FRAMES_TO_SETTLE    3.0f
#define ROLLBACK_WARM_UP    20
#define TRY_AGAIN           120
#define SOUNDS              32
#define SAME_SOUND          3
#define KEPT                64
#define SHORTEST_DELAY      2
#define LONGEST_DELAY       14
#ifndef TEST_DELAY
#define TEST_DELAY          5
#endif
#define FIRST_FRAME         20000
#define COUNT_PER_FRAME     4920000u
#define PUMPS_PER_FRAME     4
#define GIVE_UP_FRAMES      (10 * 60)
#define GIVE_UP_LOAD_FRAMES (180 * 60)
#define LINGER_FRAMES       180
#define SIDE_WORDS          3
#define BALANCE_FRAMES      32
#define HOLD_EVERY          4
#define MOST_HOLDS          3
#define FIGHT_SUMS          3
#define FRAMES_TO_BE_SURE   30
#define PLACE_VALUES        7
#define PLACES              64
#define OLDEST_PLACE        (PLACES - 14)
#define MOST_CORRECTED      0.5f
#define MOST_HEALTH_CORRECTED 0.001f

typedef struct {
    u32 nonce;
    int last;
    u16 buttons[HISTORY];
    u16 sum_frame;
    u16 sums[FIGHT_SUMS];
    signed char in_hand;
    u8 delay;
    u8 lock_delay;
    u8 can_guess;
    float place[PLACE_VALUES];
} Message;

enum { OFF, STARTING, RUNNING, LINGERING };

int input_state;
int input_frame;
int input_waits;
int input_stops;
int input_spare;
int input_mismatch;
int input_mismatch_in;
int input_odd_rolls;
int input_delay;
int input_gave_up;
int input_backs;
int input_lost;
int input_furthest_back;
int input_sound;
int input_chosen_delay;

static int side, other;
#ifdef INPUT_WATCH
static int watching;
#define WATCH_BEHIND        30
#else
#define watching            0
#endif
static int newest[2];
static int wrong_from;
static int guessed_to;
static int guess_after, start_after;
static int picture_skipped, menu_wanted;
static int lock_delay, measured_delay;
static u16 buttons[2][KEPT];
static u16 held_before[2];
static u16 sums[KEPT][FIGHT_SUMS];
static u16 their_sums[KEPT][FIGHT_SUMS];
static int their_sum_frames[KEPT];
#define VALUES 10
static u32 values[KEPT][2][VALUES];
static u32 split_values[2][VALUES];
static u32 all_pressed[2];
#define ROLL_VALUES 8
static u32 rolls[KEPT][ROLL_VALUES];
static u32 split_rolls[VALUES];
static u32 roll_sum;
static int last_odd_roll;
#define ROLLERS 32
static struct { u32 code, count; } rollers[ROLLERS];
static int roller_count;
static u32 shared_seed;
static int summed;
static Message outgoing, incoming;
static int linger;
static int bad_frames, last_compared;
static float places[PLACES][2][PLACE_VALUES];
static float host_places[PLACES][PLACE_VALUES];
static int host_place_frames[PLACES];
static int place_frames[PLACES];
static int corrected_at[2];
int input_gap;
static u32 last_sign_of_life;
static int already_met;
static int done_loading, agreed_loading;
static GameObject *file_loader;
static int file_loader_id, shared_loads;
static int settling;
static struct { GameObject *loader; int loader_id, loads, done, agreed, settling; u32 roll_sum; } ours_then[KEPT];
static struct { int frame; u32 a, b; int handle; } sounds[SOUNDS];
static int next_sound;
static int counter_offset, counter_2_offset;
static int side_hidden;
static u32 last_time;
static int behind, skipped;
int input_skips;
static int in_hand_total, their_in_hand_total, balance_count;
static int frames_to_hold, settle_count;
static u16 last_watched, tapped;
static u16 layout_from[LAYOUT_BUTTONS];
static u16 menu_buttons;
static int start_pressed, menu_reads_pad;
static u32 menu_pressed, menu_presses;
static void *pause_data;

static Pad real_pads[2];
static struct { int port[2], join_state[2]; u32 rounds, time; u8 online; } before;

#ifdef INPUT_ONLINE_LOCAL_TEST
#define BOX_SIZE 32
struct { int side_plus_1; int sent, received; Message out[BOX_SIZE], in[BOX_SIZE]; int in_count; int spoil_frame; } input_box;
#define LOCAL_TEST      input_box.side_plus_1
#else
#define LOCAL_TEST      0
#endif

static u32 Count(void)
{
    u32 count;
    __asm__ volatile("mfc0 %0, $9" : "=r"(count));
    return count;
}

static void CopyWords(volatile void *to, const volatile void *from, int bytes)
{
    volatile u32 *a = to;
    const volatile u32 *b = from;

    for (; bytes > 0; bytes -= 4)
        *a++ = *b++;
}

static int Confirmed(void)
{
    int frame = newest[other] + 1;

    if (frame > input_frame)
        frame = input_frame;
    if (wrong_from >= 0 && frame > wrong_from)
        frame = wrong_from;
    return frame;
}

static void CompareSums(int frame)
{
    int i;

    if (input_mismatch || frame > Confirmed() || frame >= summed || frame < summed - KEPT || their_sum_frames[frame % KEPT] != frame + 1)
        return;
    if (sums[frame % KEPT][0] != their_sums[frame % KEPT][0] && frame > last_odd_roll) {
        last_odd_roll = frame;
        if (!input_odd_rolls++)
            CopyWords(split_rolls, rolls[frame % KEPT], sizeof(rolls[0]));
    }
    if (frame <= last_compared)
        return;
    last_compared = frame;
    if (sums[frame % KEPT][1] == their_sums[frame % KEPT][1] && sums[frame % KEPT][2] == their_sums[frame % KEPT][2]) {
        bad_frames = input_mismatch_in = 0;
        return;
    }
    if (!bad_frames++)
        CopyWords(split_values, values[frame % KEPT], sizeof(split_values));
    for (i = 1; i < FIGHT_SUMS; i++)
        if (sums[frame % KEPT][i] != their_sums[frame % KEPT][i])
            input_mismatch_in |= 1 << i;
    if (bad_frames >= FRAMES_TO_BE_SURE)
        input_mismatch = frame + 2 - bad_frames;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
int lost_log[1 + 6 * 16];
u32 events[1 + 4 * 256];
static void Event(int what, int number)
{
    u32 *entry = events + 1 + 4 * (events[0]++ & 255);

    if (lost_log[0] || input_mismatch) {
        events[0]--;
        return;
    }
    entry[0] = what;
    entry[1] = input_frame;
    entry[2] = newest[other];
    entry[3] = number;
}
#else
#define Event(what, number) ((void)0)
#endif

static void TakeMessage(const Message *message)
{
    int frame, i;

    if (input_state != STARTING && input_state != RUNNING)
        return;
    if (newest[other] < 0)
        incoming.nonce = message->nonce;
    else if (incoming.nonce != message->nonce)
        return;
    if (message->last - newest[other] > HISTORY || message->last >= input_frame + KEPT)
        return;
    for (frame = newest[other] + 1; frame <= message->last; frame++) {
        u16 now = message->buttons[message->last - frame];

        if (input_state == RUNNING && frame <= guessed_to && wrong_from < 0 && now != buttons[other][frame % KEPT])
            wrong_from = frame, Event(1, frame);
        buttons[other][frame % KEPT] = now;
    }
    if (message->last >= newest[other]) {
        if (message->last > newest[other])
            newest[other] = message->last;
        CopyWords(&incoming, message, sizeof(Message));
    }

    if (message->sum_frame != 0xFFFF && input_state == RUNNING) {
        frame = input_frame - (short)(input_frame - message->sum_frame);
        if (frame < 0)
            return;
        their_sum_frames[frame % KEPT] = frame + 1;
        for (i = 0; i < FIGHT_SUMS; i++)
            their_sums[frame % KEPT][i] = message->sums[i];
        if (side == 1 && frame >= 0) {
            CopyWords(host_places[frame % PLACES], message->place, sizeof(message->place));
            host_place_frames[frame % PLACES] = frame + 1;
        }
        CompareSums(frame);
    }
}

void InputOnline_Message(const Message *message)
{
    TakeMessage(message);
}

static void HideSide(int hide)
{
    static const struct { u32 address, offline; } words[SIDE_WORDS] = {
        { 0x0064C7C0, 5 },
        { 0x0064C7C4, 5 },
        { 0x0064EAA8, 0 },
    };
    static u32 online[SIDE_WORDS];
    int i;

    if (hide == side_hidden)
        return;
    side_hidden = hide;
    for (i = 0; i < SIDE_WORDS; i++) {
        if (hide) {
            online[i] = WORD(words[i].address);
            WORD(words[i].address) = words[i].offline;
        } else {
            WORD(words[i].address) = online[i];
        }
    }
}

static void RealCounters(int sign)
{
    if (sign > 0)
        HideSide(0);
    FRAME_COUNTER += sign * counter_offset;
    FRAME_COUNTER_2 += sign * counter_2_offset;
    if (sign < 0 && (input_state == STARTING || input_state == RUNNING))
        HideSide(1);
}

#ifdef INPUT_WATCH
static void TakeWatched(int player, const Message *message)
{
    int frame;

    if (player == 0) {
        TakeMessage(message);
        return;
    }
    if (input_state != STARTING && input_state != RUNNING)
        return;
    if (newest[1] < 0)
        outgoing.nonce = message->nonce;
    else if (outgoing.nonce != message->nonce)
        return;
    if (message->last - newest[1] > HISTORY || message->last >= input_frame + KEPT)
        return;
    for (frame = newest[1] + 1; frame <= message->last; frame++)
        buttons[1][frame % KEPT] = message->buttons[message->last - frame];
    if (message->last > newest[1])
        newest[1] = message->last;
}

static int FramesToWatch(void)
{
    return (newest[0] < newest[1] ? newest[0] : newest[1]) - input_frame;
}
#endif

static void PumpNetwork(void)
{
#ifdef INPUT_ONLINE_LOCAL_TEST
    if (LOCAL_TEST) {
        RealCounters(1);
        while (input_box.received != *(volatile int *)&input_box.in_count) {
#ifdef INPUT_WATCH
            if (watching)
                TakeWatched(input_box.received & 1, &input_box.in[input_box.received % BOX_SIZE]);
            else
#endif
            TakeMessage(&input_box.in[input_box.received % BOX_SIZE]);
            input_box.received++;
        }
        RealCounters(-1);
        return;
    }
#endif
    RealCounters(1);
    RunNetwork();
    RealCounters(-1);
}

static void SendMessage(void)
{
    if (watching)
        return;
#ifdef INPUT_ONLINE_LOCAL_TEST
    if (LOCAL_TEST) {
        CopyWords(&input_box.out[input_box.sent % BOX_SIZE], &outgoing, sizeof(Message));
        input_box.sent++;
        return;
    }
#endif
    RealCounters(1);
    SendToOpponent(MESSAGE, &outgoing);
    RealCounters(-1);
}

static int MayGuess(void);
static int CanGuess(void);

static void WriteMessage(void)
{
    int i, frame;

    outgoing.last = newest[side];
    for (i = 0; i < HISTORY; i++)
        outgoing.buttons[i] = newest[side] - i >= 0 ? buttons[side][(newest[side] - i) % KEPT] : 0;
    frame = Confirmed();
    if (frame >= summed)
        frame = summed - 1;
    outgoing.sum_frame = frame >= 0 ? frame : 0xFFFF;
    if (frame >= 0) {
        for (i = 0; i < FIGHT_SUMS; i++)
            outgoing.sums[i] = sums[frame % KEPT][i];
        CopyWords(outgoing.place, places[frame % PLACES][frame & 1], sizeof(outgoing.place));
    }
    i = newest[other] - input_frame;
    outgoing.in_hand = i < -100 ? -100 : i > 100 ? 100 : i;
    outgoing.delay = input_delay;
    outgoing.lock_delay = measured_delay;
    outgoing.can_guess = MayGuess();
}

#define UseProfileControls  ((void (*)(Player *))0x00281550)

static void LoadControls(void)
{
    Player *player = side ? PLAYER_2 : PLAYER_1;
    int joined = player->join_state;

    if (PLAYER_PORT(player) != 0 && PLAYER_PORT(player) != 1)
        return;
    player->join_state = 2;
    UseProfileControls(player);
    player->join_state = joined;
}

static void Begin(void)
{
    volatile u32 *word;
    int i;

    side = LOCAL_TEST ? (LOCAL_TEST - 1) & 1 : LOCAL_SIDE;
    if (side != 0 && side != 1)
        return;
#ifdef INPUT_WATCH
    watching = LOCAL_TEST == 3;
    if (watching)
        side = 1;
#endif
    other = 1 - side;

    LoadControls();
    CopyWords(real_pads, PADS, sizeof(real_pads));
    for (i = 0; i < 2; i++) {
        Player *player = i ? PLAYER_2 : PLAYER_1;
        before.port[i] = PLAYER_PORT(player);
        before.join_state[i] = player->join_state;
        PLAYER_PORT(player) = i;
        player->join_state = 2;
        newest[i] = -1;
        held_before[i] = 0;
    }
    before.online = GAME_FLAGS_4 & ONLINE_FLAG;
    before.rounds = ROUNDS_TO_WIN;
    before.time = ROUND_TIME;
    ROUNDS_TO_WIN = ONLINE_ROUNDS;
    ROUND_TIME = ONLINE_ROUND_TIME;
    ROUND_TIMER = ONLINE_ROUND_TIME;

    DestroyAllWithId(OPPONENT_PROCESS);
    GAME_FLAGS_4 &= ~ONLINE_FLAG;

    for (word = (volatile u32 *)MOVE_HISTORY; word < (volatile u32 *)MOVE_HISTORY_END; word++)
        *word = 0;
    for (i = 0; i < 4; i++)
        WORD(0x0064C3AC + 4 * i) = -1;
    WORD(0x0064E0E4) = 0;
    WORD(0x0064E0E8) = WORD(0x0064E0EC) = 0;

    for (i = 0; i < LAYOUT_BUTTONS; i++) {
        int port = before.port[side];
        const u32 *layout = port == 0 || port == 1 ? real_pads[port].layout : 0;
        layout_from[i] = layout ? layout[3 * i] : 1 << i;
    }

    input_delay = LOCAL_TEST ? TEST_DELAY + side : (int)(FramesToOpponent() + 1.99f);
    if (input_delay < SHORTEST_DELAY)
        input_delay = SHORTEST_DELAY;
    if (input_delay > LONGEST_DELAY)
        input_delay = LONGEST_DELAY;
    lock_delay = measured_delay = input_delay;
    guessed_to = -1;
    wrong_from = -1;
    picture_skipped = menu_wanted = settling = next_sound = 0;
    input_backs = input_furthest_back = input_lost = 0;
    start_after = 0;
    incoming.can_guess = 0;
    for (i = 0; i < SOUNDS; i++)
        sounds[i].frame = -100;
    Rollback_Stop();

    outgoing.nonce = Count() | 1;
    input_stops = input_spare = rolls[0][0] = 0;
    input_odd_rolls = last_odd_roll = roller_count = roll_sum = 0;
    input_frame = input_waits = input_mismatch = input_mismatch_in = 0;
    input_gave_up = summed = 0;
    all_pressed[0] = all_pressed[1] = 0;
    for (i = 0; i < KEPT; i++)
        their_sum_frames[i] = 0;
    for (i = 0; i < PLACES; i++)
        host_place_frames[i] = place_frames[i] = 0;
    bad_frames = input_gap = 0;
    last_compared = corrected_at[0] = corrected_at[1] = -1;
    start_pressed = menu_buttons = 0;
    menu_pressed = menu_presses = 0;
    in_hand_total = their_in_hand_total = balance_count = 0;
    frames_to_hold = settle_count = 0;
    last_time = behind = skipped = input_skips = 0;
    last_watched = tapped = 0;
    counter_offset = counter_2_offset = 0;
    done_loading = agreed_loading = shared_loads = 0;
    file_loader = 0;
    input_state = STARTING;
    HideSide(1);
}

static void PadsForMenu(int on);

static void End(int next_state)
{
    int i;

    PadsForMenu(0);
    if (input_state != STARTING && input_state != RUNNING)
        return;
    Rollback_Stop();
    CopyWords(PADS, real_pads, sizeof(real_pads));
    for (i = 0; i < 2; i++) {
        Player *player = i ? PLAYER_2 : PLAYER_1;
        PLAYER_PORT(player) = before.port[i];
        player->join_state = before.join_state[i];
    }
    ROUNDS_TO_WIN = before.rounds;
    ROUND_TIME = before.time;
    GAME_FLAGS_4 |= before.online;
    RealCounters(1);
    counter_offset = counter_2_offset = 0;
    linger = LINGER_FRAMES;
    input_state = next_state;
}

static void GiveUp(void)
{
    input_gave_up = 1;
    End(OFF);
}

void InputOnline_MakeFighters(void)
{
    already_met = 0;
    if (LOCAL_TEST) {
        WaitFrames(1.0f + 25.0f * (LOCAL_TEST - 1));
        Begin();
    } else if ((GAME_FLAGS_4 & ONLINE_FLAG) && !(GAME_FLAGS_4 & NOT_LOADED_FLAG) && SESSION
               && (MODE == 0 || MODE == 1)) {
        MeetingPoint(LAST_MEETING_POINT);
        already_met = 1;
        if (SESSION)
            Begin();
    }
    if (input_state == STARTING)
        WaitFrames(1.0f);
    MakeFighters();
}

#define PAUSE_ID            0x208B
#define TEXT_CLASS          0x00649840
#define TEXT_TYPE           0x54455854
#define LOADING_STEP        20
#define SetScreenText       ((void (*)(ScreenText *, const char *))0x002F57A0)
#define FindScreenString    ((const char *(*)(void *table, const char *key))0x00240370)

typedef struct {
    u32 class;
    u32 type;
    u32 unknown;
    struct {
        u32 unknown[4];
        const char *key;
    } *source;
    u32 unknown_2[3];
    const char *text;
} ScreenText;

static ScreenText *loading_text;
static u32 last_drawn;

static int IsLoading(const char *key)
{
    static const char loading[] = "LOADING___";
    u32 i;

    if ((u32)key < 0x00100000 || (u32)key >= 0x02000000)
        return 0;
    for (i = 0; i < sizeof(loading); i++)
        if (key[i] != loading[i])
            return 0;
    return 1;
}

__asm__(".text\n.set push\n.set noreorder\n.globl InputOnline_ScreenString\n"
        "InputOnline_ScreenString:\n    j ScreenString\n    move $6, $16\n.set pop\n");

const char *ScreenString(void *table, const char *key, ScreenText *text)
{
    if (IsLoading(key))
        loading_text = text;
    return FindScreenString(table, key);
}

static void DrawLoading(int for_opponent)
{
    static const char *const texts[LANGUAGE_CHOICES][2] = {
        { "loading", "waiting for opponent" },
        { "CARGANDO", "ESPERANDO AL RIVAL" },
        { "L\304DT", "WARTE AUF GEGNER" },
        { "CHARGEMENT", "EN ATTENTE DU RIVAL" },
        { "CARICAMENTO", "IN ATTESA DEL RIVALE" },
        { "CARREGANDO", "ESPERANDO O RIVAL" },
    };
    static char lines[2][32];
    static int frames, line, shown;
    ScreenText *text = loading_text;

    if (text && text->class == TEXT_CLASS && text->type == TEXT_TYPE && IsLoading(text->source->key)) {
        int step = frames++ / LOADING_STEP % 4 + 4 * for_opponent;

        if (text->text != lines[line] || step != shown) {
            shown = step;
            line ^= 1;
            FormatText(lines[line], "%s%s", texts[Language_Texts][for_opponent], "..." + 3 - step % 4);
            SetScreenText(text, lines[line]);
        }
    }
    if (DRAWING_READY)
        DrawFrame();
    ShowFrame();
    last_drawn = Count();
}

static void StillLoading(void)
{
    LoadFromDisc();
    if ((GAME_FLAGS_0 & DRAWING_OFF_FLAG) && Count() - last_drawn >= COUNT_PER_FRAME)
        DrawLoading(0);
    if (Count() - last_sign_of_life < COUNT_PER_FRAME)
        return;
    last_sign_of_life = Count();
    PumpNetwork();
    if (input_state == RUNNING) {
        counter_offset++;
        counter_2_offset++;
        SendMessage();
    }
}

static void OnMainStack(void (*function)(void))
{
    void OnStack(void (*function)(void), u32 stack);
    OnStack(function, (MAIN_STACK - 64) & ~63u);
}

typedef u32 Loading(u32 a, u32 b, u32 c, u32 d, u32 e);

static int Sharing(void) { return input_state == STARTING || input_state == RUNNING; }

static void Settle(void)
{
    if (!Sharing())
        return;
    settling = 1;
    WaitFrames(FRAMES_TO_SETTLE);
    settling = 1;
}

static void StartSharedLoad(void)
{
    int left_behind;

    Settle();
    while (Sharing() && file_loader && file_loader->id == file_loader_id) {
        settling = 1;
        WaitFrames(1.0f);
    }
    Rollback_Stop();
    left_behind = file_loader != 0;
    file_loader = CURRENT_PROCESS;
    file_loader_id = file_loader->id;
    settling = 0;
    shared_loads++;
    if (left_behind) {
        done_loading = agreed_loading;
        WaitFrames(LONGEST_DELAY + 2.0f);
    }
}

static void FinishSharedLoad(void)
{
    int done = agreed_loading ? 0 : DONE_LOADING;

    done_loading = !agreed_loading;
    while (Sharing() && ((buttons[0][input_frame % KEPT] & DONE_LOADING) != done
                         || (buttons[1][input_frame % KEPT] & DONE_LOADING) != done))
        WaitFrames(1.0f);
    agreed_loading = done_loading;
    file_loader = 0;
}

static int IsPauseMenu(const GameObject *process)
{
    return *(const int *)((const char *)process + 8) == PAUSE_ID;
}

static void PauseForDisc(void)
{
    GameObject *process = CURRENT_PROCESS;

    if (!process || !WORD((u32)process + PROCESS_STACK))
        LoadFromDisc();
    else if (input_state == RUNNING && !IsPauseMenu(process) && (watching || (GAME_FLAGS_0 & DRAWING_OFF_FLAG)))
        OnMainStack(StillLoading);
    else
        WaitFrames(1.0f);
}

static u32 Load(Loading *load, int together, u32 a, u32 b, u32 c, u32 d, u32 e)
{
    GameObject *process = CURRENT_PROCESS;
    u32 result;

    if (input_state != RUNNING || !process || !WORD((u32)process + PROCESS_STACK) || IsPauseMenu(process)
        || (file_loader == process && file_loader_id == process->id))
        return load(a, b, c, d, e);
    if (!(GAME_FLAGS_0 & DRAWING_OFF_FLAG))
        together = 1;
    if (together)
        StartSharedLoad();
    else
        Rollback_Stop();
    result = load(a, b, c, d, e);
    if (together)
        FinishSharedLoad();
    else
        WaitFrames(1.0f);
    return result;
}

static u32 WaitUntilRead(u32 file, u32 result, u32 c, u32 d, u32 e)
{
    while (WORD(file) && !FileIsDone(WORD(file), (void *)result))
        PauseForDisc();
    return 0;
}

void InputOnline_WaitForFile(u32 file, u32 result)
{
    if (file && WORD(file) && result)
        Load(WaitUntilRead, 0, file, result, 0, 0, 0);
}

void InputOnline_WaitForPiece(u32 piece)
{
    u32 request = WORD(piece + 4), result[2];

    while (request && BYTE(request + 12) && !WORD(request + 4)) {
        PauseForDisc();
        if (BYTE(piece + 29))
            return;
        if (request != WORD(piece + 4) || WORD(request + 20) != piece)
            return;
    }
    if (request && WORD(request + 4))
        WaitUntilRead(request + 4, (u32)result, 0, 0, 0);
}

#define LOADING(name, together) \
    Loading Original_##name; \
    u32 InputOnline_##name(u32 a, u32 b, u32 c, u32 d, u32 e) \
    { \
        return Load(Original_##name, together, a, b, c, d, e); \
    }

LOADING(LoadCopy, 0)
LOADING(LoadCopy2, 0)
LOADING(LoadSome, 0)
LOADING(WaitForSection, 0)
LOADING(WaitForSection2, 0)
#ifdef INPUT_WATCH
#define SOUND_STATES        0x0059BC34
#define SOUND_COUNT         344
#define SOUND_IS_LOADING    1
#define LONGEST_SOUND_WAIT  1800

#define UpdateSounds        ((void (*)(void))0x003152C0)

static void LoadSounds(void)
{
    StillLoading();
    UpdateSounds();
}

static int SoundsAreLoading(void)
{
    int i;

    for (i = 0; i < SOUND_COUNT; i++)
        if (WORD(SOUND_STATES + 40 * i) == SOUND_IS_LOADING)
            return 1;
    return 0;
}

Loading Original_WaitForSounds;

static u32 WatchForSounds(u32 a, u32 b, u32 c, u32 d, u32 e)
{
    int waited;

    for (waited = 0; watching && waited < LONGEST_SOUND_WAIT && SoundsAreLoading(); waited++) {
        u32 start = Count();

        if (CURRENT_PROCESS && WORD((u32)CURRENT_PROCESS + PROCESS_STACK))
            OnMainStack(LoadSounds);
        else
            LoadSounds();
        while (Count() - start < COUNT_PER_FRAME)
            ;
    }
    return Original_WaitForSounds(a, b, c, d, e);
}

u32 InputOnline_WaitForSounds(u32 a, u32 b, u32 c, u32 d, u32 e)
{
    return Load(WatchForSounds, 1, a, b, c, d, e);
}
#else
LOADING(WaitForSounds, 1)
#endif

void InputOnline_Loaded(int point)
{
    if (input_state == STARTING || input_state == RUNNING) {
        StartSharedLoad();
        FinishSharedLoad();
    } else if (!already_met) {
        MeetingPoint(point);
    }
}

int InputOnline_SaysYouWin(Player *winner)
{
    if (input_state == RUNNING && !watching)
        return winner->side == side;
    return !(PLAYER_1->join_state == 2 && PLAYER_2->join_state == 2);
}

int InputOnline_RoundWinner(void)
{
    int winner = RoundWinner();

    if (input_state != RUNNING || winner != DRAW)
        return winner;
    winner = Random(2) ? 2 : 1;
    (winner == 1 ? PLAYER_2 : PLAYER_1)->health = 0.0f;
    return winner;
}

void InputOnline_MatchOver(void)
{
    Settle();
    End(LINGERING);
    ShowFightBridge();
}

int InputOnline_Receive(void *session, int id, void *data, int length)
{
    if (input_state == STARTING || input_state == RUNNING) {
        if (id == MESSAGE_EXIT || id == MESSAGE_J_EXIT)
            GiveUp();
        else if (id <= LAST_FIGHT_MESSAGE && id != (MESSAGE & 0xFF))
            return 1;
    }
    return HandleMessage(session, id, data, length);
}

void InputOnline_SetFunction(GameObject *process, void (*function)(void))
{
    char *p = (char *)process;

    *(u32 *)(p + 0xF4) = *(u32 *)(p + 0xF0);
    *(void (**)(void))(p + 0xE0) = function;
    *(float *)(p + 0x0C) = input_state == RUNNING && process == PLAYER_2->process
                           && CURRENT_PROCESS == PLAYER_1->process ? 2.0f : 0.0f;
}

#define PAUSE_PRIORITY      32
#define PAUSE_DATA_SIZE     20
#define MENU_ID             0x900C
#define PAUSE_MENU          ((const char *)0x005F90A0)
#define PAUSE_SECONDS       30
#define PAUSE_SECONDS_LEFT  WORD(0x006602F0)
#define MENU_RESULT         (*(volatile int *)0x0064E084)
#define MENU_PLAYER         WORD(0x0064EB58)
#define NO_PAUSE            WORD(0x0064E0FC)
#define RESULT_MAIN_MENU    4
#define OpenMenu            ((void (*)(const char *name, int group, void *, void *))0x002F1AD0)
#define FreeMenu            ((void (*)(const char *name, int group))0x002F1A10)
#define MemoryLayout        ((int (*)(void))0x0019C520)
#define GameState           ((int (*)(void))0x00185E90)
#define PlayerCanAct        ((int (*)(Player *))0x00281BF0)
#define QuietSound          ((void (*)(void))0x00129920)
#define NormalSound         ((void (*)(void))0x001298F0)
#define MenuFrame           ((float (*)(void))0x002F1DC0)
#define MenuStickRepeat     ((float (*)(void))0x002F1020)
#define MenuButtonRepeat    ((float (*)(void))0x002F13B0)
#define STATE_FIGHT         6

static void PadsForMenu(int on)
{
    static Pad fight_pads[2];

    if (on == menu_reads_pad)
        return;
    menu_reads_pad = on;
    if (on) {
        CopyWords(fight_pads, PADS, sizeof(fight_pads));
        CopyWords(PADS, real_pads, sizeof(real_pads));
        PADS[before.port[side] & 1].layout = (const void *)DEFAULT_LAYOUT;
        PADS[before.port[side] & 1].pressed = menu_pressed;
        GAME_FLAGS_4 |= ONLINE_FLAG;
        HideSide(0);
    } else {
        CopyWords(PADS, fight_pads, sizeof(fight_pads));
        if (input_state == STARTING || input_state == RUNNING) {
            GAME_FLAGS_4 &= ~ONLINE_FLAG;
            HideSide(1);
        }
    }
}

static float RunMenu(float (*function)(void))
{
    float sleep;

    if (input_state != RUNNING || !FindProcess(PAUSE_ID))
        return function();
    PadsForMenu(1);
    sleep = function();
    PadsForMenu(0);
    return sleep;
}

float InputOnline_MenuFrame(void) { return RunMenu(MenuFrame); }
float InputOnline_MenuStickRepeat(void) { return RunMenu(MenuStickRepeat); }
float InputOnline_MenuButtonRepeat(void) { return RunMenu(MenuButtonRepeat); }

static int MenuGroup(void)
{
    switch (MemoryLayout()) {
    case 1: case 3:                     return 0x0008002A;
    case 2:                             return 0x000F0030;
    case 4:                             return 0x00100031;
    case 8: case 9: case 10: case 12:   return 0x00200066;
    case 13:                            return 0x0006003C;
    default:                            return 0x00050011;
    }
}

static float PauseProcess(void)
{
    int group = MenuGroup();
    int result;

    MENU_PLAYER = side;
    QuietSound();
    OpenMenu(PAUSE_MENU, group, 0, 0);
    PAUSE_SECONDS_LEFT = PAUSE_SECONDS;
    while (FindProcess(MENU_ID))
        WaitFrames(1.0f);
    result = MENU_RESULT;
    NormalSound();
    if (result == RESULT_MAIN_MENU) {
        End(OFF);
        ((void (*)(int))0x00127110)(1);
        ((void (*)(void))0x00185D30)();
        ((void (*)(int))0x00185D60)(8);
        if (WORD(0x0064E128))
            ((void (*)(void))0x00169450)();
        Process_Start(3, MAIN_MENU_PROCESS);
    }
    FreeMenu(PAUSE_MENU, group);
    return -1.0f;
}

static void OpenPauseMenu(void)
{
    int pressed = start_pressed;

    start_pressed = 0;
    PADS[0].owner = PLAYER_1;
    PADS[1].owner = PLAYER_2;
    if (pressed && GameState() == STATE_FIGHT && !NO_PAUSE && !(GAME_FLAGS_0 & DRAWING_OFF_FLAG)
        && !FindProcess(MENU_ID) && !FindProcess(PAUSE_ID) && PlayerCanAct(side ? PLAYER_2 : PLAYER_1))
        menu_wanted = 1;
    if (menu_wanted && newest[other] >= input_frame && wrong_from < 0) {
        menu_wanted = 0;
        Rollback_Stop();
        menu_presses &= ~BUTTON_START;
        CreateBigProcess(PAUSE_ID, PAUSE_PRIORITY, (void (*)(void))PauseProcess, PAUSE_DATA_SIZE, &pause_data);
    }
}

static u16 ReadLocalPad(void)
{
    int port = before.port[side];
    u8 flags = GAME_FLAGS_4;
    u16 result = 0;
    int i;

    if ((port != 0 && port != 1) || PadState(port, 0) == 0)
        return 0;
    CopyWords(PADS, real_pads, sizeof(real_pads));
    GAME_FLAGS_4 = flags | ONLINE_FLAG;
    ReadPads();
    GAME_FLAGS_4 = flags;
    CopyWords(real_pads, PADS, sizeof(real_pads));
    for (i = 0; i < LAYOUT_BUTTONS; i++)
        if (real_pads[port].held & layout_from[i])
            result |= 1 << i;
    menu_presses |= real_pads[port].pressed;
    if (FindProcess(PAUSE_ID))
        start_pressed = 0;
    else if (real_pads[port].pressed & BUTTON_START)
        start_pressed = 1;
    result &= ~BUTTON_START;
    menu_buttons = FindProcess(PAUSE_ID) ? result : menu_buttons & result;
    return result & ~menu_buttons;
}

static void WatchForTaps(void)
{
    u16 now = ReadLocalPad();

    tapped |= now & ~last_watched;
    last_watched = now;
}

static u16 ReadLocalButtons(void)
{
    u16 result;

    WatchForTaps();
    result = last_watched | tapped;
    tapped = 0;
    return result | (done_loading ? DONE_LOADING : 0);
}

static u16 Sum(u32 sum)
{
    return sum ^ (sum >> 16);
}

#define FLOAT(address)      (*(volatile float *)(address))
#define HEALTH_STEPS        73.0f

static volatile float *PlaceValue(Player *player, int i)
{
    if (!player->fighter || !player->body)
        return 0;
    if (i == PLACE_VALUES - 1)
        return &FLOAT((u32)player + 0x0C);
    return &FLOAT((u32)player->body + (i < 3 ? 0xC0 : 0xD0 - 12) + 4 * i);
}

static void CorrectPlaces(void)
{
    int player, i, frame;

    if (side != 1)
        return;
    for (player = 0; player < 2; player++) {
        for (frame = Confirmed(); frame > corrected_at[player] && frame > input_frame - OLDEST_PLACE; frame--)
            if ((frame & 1) == player && host_place_frames[frame % PLACES] == frame + 1
                && place_frames[frame % PLACES] == frame + 1)
                break;
        if (frame <= corrected_at[player] || frame <= input_frame - OLDEST_PLACE)
            continue;
        for (i = 0; i < PLACE_VALUES; i++) {
            volatile float *value = PlaceValue(player ? PLAYER_2 : PLAYER_1, i);
            float off = host_places[frame % PLACES][i] - places[frame % PLACES][player][i];
            float size = off < 0 ? -off : off;

            if (!value)
                break;
            if (off == 0)
                continue;
            if (i < 3 && size * 10000.0f > input_gap)
                input_gap = size < 100.0f ? (int)(size * 10000.0f) : 1000000;
            if (i == PLACE_VALUES - 1) {
                if (size < MOST_HEALTH_CORRECTED && *value > MOST_HEALTH_CORRECTED)
                    *value += off;
            } else if (size < MOST_CORRECTED) {
                *value += off;
            }
        }
        corrected_at[player] = input_frame;
    }
}

static void SumFight(void)
{
    static const u16 body_fields[] = { 0x34, 0xC0, 0xC4, 0xC8, 0xD0, 0xD4, 0xF0 };
    u16 *result = sums[input_frame % KEPT];
    u32 sum;
    int i, k;

    ours_then[input_frame % KEPT].roll_sum = roll_sum;
    place_frames[input_frame % PLACES] = input_frame + 1;
    result[0] = Sum(roll_sum);
    for (i = 0; i < 2; i++) {
        Player *player = i ? PLAYER_2 : PLAYER_1;
        u32 *value = values[input_frame % KEPT][i];

        for (k = 0; k < VALUES; k++)
            value[k] = 0;
        all_pressed[i] = all_pressed[i] * 31 + buttons[i][input_frame % KEPT];
        value[VALUES - 1] = all_pressed[i];
        sum = ROUND_TIMER;
        if (player->fighter && player->body && !(GAME_FLAGS_0 & DRAWING_OFF_FLAG)) {
            value[0] = WORD((u32)player->fighter + 0x388);
            value[1] = WORD((u32)player + 0x0C);
            sum = (sum * 31 + value[0]) * 31 + (u32)(FLOAT((u32)player + 0x0C) * HEALTH_STEPS + 0.5f);
            for (k = 0; k < sizeof(body_fields) / sizeof(body_fields[0]); k++)
                value[2 + k] = WORD((u32)player->body + body_fields[k]);
        }
        for (k = 0; k < PLACE_VALUES; k++) {
            volatile float *from = PlaceValue(player, k);
            places[input_frame % PLACES][i][k] = from ? *from : 0;
        }
        result[1 + i] = Sum(sum);
    }
#ifdef INPUT_ONLINE_LOCAL_TEST
    if (input_box.spoil_frame && input_frame >= input_box.spoil_frame)
        result[2] ^= 1;
#endif
    summed = input_frame + 1;
    rolls[summed % KEPT][0] = 0;
    roll_sum = roller_count = 0;
    for (i = last_compared + 1 > input_frame - KEPT ? last_compared + 1 : input_frame - KEPT + 1; i <= input_frame; i++)
        if (i >= 0)
            CompareSums(i);
}

#define ROUND_IS_ON         ((GAME_FLAGS_0 & 0x3C) == 0x04)

int InputOnline_IsShared(void)
{
    return input_state == RUNNING;
}

static int MayGuess(void)
{
    if (watching)
        return 0;
    return Rollback_IsOn() && !OnlineMenu_RollbackOff() && input_frame >= guess_after && ROUND_IS_ON && !settling && !file_loader && !menu_wanted;
}

static int FramesToGuess(void)
{
    int needed = lock_delay - incoming.delay;

    return needed < LEAST_GUESSED ? LEAST_GUESSED : needed > MOST_GUESSED ? MOST_GUESSED : needed;
}

static int CanGuess(void)
{
    int first = wrong_from >= 0 ? wrong_from : newest[other] + 1;
    int saved = Rollback_Nearest(first);

    if (!MayGuess() || input_frame - newest[other] > FramesToGuess() || saved < 0 || input_frame - saved >= ROLLBACK_FRAMES)
        return 0;
    return saved == Rollback_NewestSaved() || Rollback_HasRoom(saved);
}

static void GuessButtons(void)
{
    int frame;

    for (frame = newest[other] + 1; frame <= input_frame; frame++)
        buttons[other][frame % KEPT] = newest[other] >= 0 ? buttons[other][newest[other] % KEPT] : 0;
}

static void WaitOneFrame(void)
{
    int i;

    for (i = 0; i < PUMPS_PER_FRAME; i++) {
        u32 start = Count();

        if (i == 0 || !(GAME_FLAGS_0 & DRAWING_OFF_FLAG))
            PumpNetwork();
        if (newest[other] >= input_frame || input_state != RUNNING || CanGuess())
            return;
        if (GAME_FLAGS_0 & DRAWING_OFF_FLAG) {
            DrawLoading(1);
            break;
        }
        WatchForTaps();
        while (Count() - start < COUNT_PER_FRAME / PUMPS_PER_FRAME)
            ;
    }
    counter_offset++;
    counter_2_offset++;
    if (!(GAME_FLAGS_0 & DRAWING_OFF_FLAG))
        input_stops++;
}

#ifdef INPUT_WATCH
static void WaitToWatch(void)
{
    u32 start = Count();

    if (GAME_FLAGS_0 & DRAWING_OFF_FLAG)
        DrawLoading(1);
    while (Count() - start < COUNT_PER_FRAME)
        ;
    PumpNetwork();
    counter_offset++;
    counter_2_offset++;
}
#endif

static void WaitForOpponent(void)
{
    int waited = 0;

#ifdef INPUT_WATCH
    if (watching) {
        PumpNetwork();
        while (input_state == RUNNING && FramesToWatch() < (input_frame ? 0 : WATCH_BEHIND)) {
            if (waited++ >= GIVE_UP_LOAD_FRAMES) {
                GiveUp();
                return;
            }
            WaitToWatch();
        }
        return;
    }
#endif

    if (newest[other] < input_frame)
        PumpNetwork();
    while (input_state == RUNNING && newest[other] < input_frame && !CanGuess()) {
        int longest = GAME_FLAGS_0 & DRAWING_OFF_FLAG ? GIVE_UP_LOAD_FRAMES : GIVE_UP_FRAMES;

        if (waited++ >= longest || (!LOCAL_TEST && !SESSION)) {
            GiveUp();
            return;
        }
        if (waited == 1 && !(GAME_FLAGS_0 & DRAWING_OFF_FLAG))
            input_waits++;
        WaitOneFrame();
        SendMessage();
    }
    GuessButtons();
    if (newest[other] < input_frame)
        guessed_to = input_frame;
    Event(5, Rollback_NewestSaved());
}

static void HoldOneFrame(void)
{
    int i;

    for (i = 0; i < PUMPS_PER_FRAME; i++) {
        u32 start = Count();

        WatchForTaps();
        while (Count() - start < COUNT_PER_FRAME / PUMPS_PER_FRAME)
            ;
    }
}

static void MeasureDelay(int both_ways)
{
    int needed = (both_ways + BALANCE_FRAMES) / (BALANCE_FRAMES * 2) + SPARE_FRAMES;

    if (needed < SHORTEST_DELAY)
        needed = SHORTEST_DELAY;
    if (needed > LONGEST_LOCK)
        needed = LONGEST_LOCK;
    if (needed > measured_delay || needed < measured_delay - 1)
        measured_delay = needed;
}

static void StayLevel(void)
{
    int ahead;

    if (settle_count > 0) {
        settle_count--;
        if (frames_to_hold > 0 && settle_count % HOLD_EVERY == 0) {
            frames_to_hold--;
            HoldOneFrame();
            behind -= COUNT_PER_FRAME;
        }
        return;
    }
    in_hand_total += newest[other] - input_frame - incoming.delay;
    their_in_hand_total += incoming.in_hand - input_delay;
    if (++balance_count < BALANCE_FRAMES)
        return;
    ahead = their_in_hand_total - in_hand_total;
    if (ahead >= BALANCE_FRAMES * 5 / 4) {
        frames_to_hold = (ahead + BALANCE_FRAMES / 2) / (BALANCE_FRAMES * 2);
        if (frames_to_hold < 1)
            frames_to_hold = 1;
        if (frames_to_hold > MOST_HOLDS)
            frames_to_hold = MOST_HOLDS;
        settle_count = frames_to_hold * HOLD_EVERY + LONGEST_DELAY;
    }
    input_spare = in_hand_total * 10 / BALANCE_FRAMES;
    MeasureDelay(-(in_hand_total + their_in_hand_total));
    in_hand_total = their_in_hand_total = balance_count = 0;
}

static int corrected_then[KEPT][2];

void InputOnline_ReadPads(void);

#ifndef STEP
#define STEP(n)
#endif
static void PoseFighters(void)
{
    int second = POSE_COUNTER & 1, both = POSE_BOTH || POSE_BOTH_2;

    if (DRAWING_IS_OFF || !(FightersToPose() & 1))
        return;
    if (both)
        POSE_BOTH = 0;
    PoseFighter(0x0066012C, both ? 0 : !second);
    PoseFighter(0x00660174, both ? 0 : second);
    POSE_COUNTER++;
}

static void __attribute__((noinline)) RunFrameAgain(void)
{
    ResetDetail();
    EmptyParticleBuffers();
    PoseFighters();
    FRAME_COUNTER++;
    if (!PAUSED && !COUNTER_2_STOPPED)
        FRAME_COUNTER_2++;
    STEP(0);
    SumFight(); STEP(1);
    CorrectPlaces(); STEP(2);
    UpdateTimers(); STEP(3);
    InputOnline_ReadPads(); STEP(4);
    UpdatePressed(); STEP(5);
    CountSeconds(); STEP(6);
    if (!IsFadeRunning() && IsBetweenScreens())
        RunBetweenScreens();
    if (!PAUSED)
        RunPadHandlers();
    SetFrameLength(); STEP(7);
    RunProcesses(); STEP(8);
    __asm__ volatile("" : : : "$16", "$17", "$18", "$19", "$20", "$21", "$22", "$23", "$30",
                     "$f20", "$f22", "$f24", "$f26", "$f28", "$f30");
}

static void SaveFrame(void)
{
    Event(4, input_frame + 1);
    int next = input_frame + 1, i = next % KEPT;

    corrected_then[i][0] = corrected_at[0];
    corrected_then[i][1] = corrected_at[1];
    ours_then[i].loader = file_loader;
    ours_then[i].loader_id = file_loader_id;
    ours_then[i].loads = shared_loads;
    ours_then[i].done = done_loading;
    ours_then[i].agreed = agreed_loading;
    ours_then[i].settling = settling;
    Rollback_Save(next);
}

static int NeedsSave(void)
{
    int next = input_frame + 1, newest_saved = Rollback_NewestSaved(), saved;

    if (!Rollback_IsOn() || newest[other] >= next)
        return 0;
    saved = Rollback_Nearest(newest[other] + 1);
    if (saved >= 0 && newest[other] < input_frame && next - saved > ROLLBACK_FRAMES)
        return 0;
    return newest_saved < 0 || next - newest_saved >= SAVE_EVERY || saved < 0;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
#endif
static void PlayAgainFrom(int frame)
{
    int now = input_frame, i;

    GuessButtons();
    wrong_from = -1;
#ifdef INPUT_ONLINE_LOCAL_TEST
    if (Rollback_Nearest(frame) < 1 && lost_log[0] < 16) {
        int *entry = lost_log + 1 + 6 * lost_log[0]++;
        entry[0] = now;
        entry[1] = frame;
        entry[2] = newest[other];
        entry[3] = Rollback_NewestSaved();
        entry[4] = Rollback_OldestSaved();
        entry[5] = Rollback_IsOn();
    }
#endif
    frame = Rollback_Nearest(frame);
    if (frame < 1) {
        input_lost++;
        return;
    }
    input_backs++;
    if (now + 1 - frame > input_furthest_back)
        input_furthest_back = now + 1 - frame;
    Event(3, frame);
    Rollback_GoTo(frame);
    for (i = 0; i < 2; i++) {
        held_before[i] = buttons[i][(frame - 1) % KEPT] & ~DONE_LOADING;
        all_pressed[i] = values[(frame - 1) % KEPT][i][VALUES - 1];
        corrected_at[i] = corrected_then[frame % KEPT][i];
    }
    i = frame % KEPT;
    file_loader = ours_then[i].loader;
    file_loader_id = ours_then[i].loader_id;
    shared_loads = ours_then[i].loads;
    done_loading = ours_then[i].done;
    agreed_loading = ours_then[i].agreed;
    settling = ours_then[i].settling;
    roll_sum = 0;
    rollback_replaying = 1;
    for (input_frame = frame; input_frame <= now; input_frame++) {
        if (input_frame == frame)
            roll_sum = ours_then[i].roll_sum;
        RunFrameAgain();
        STEP(9);
        if (input_frame == newest[other] && input_frame < now)
            SaveFrame();
        STEP(10);
    }
    input_frame = now;
    ForgetTextures();
    Rollback_Done();
    rollback_replaying = 0;
}

static void StartRollback(void)
{
    if (watching || !ROUND_IS_ON || input_frame < start_after || newest[other] < input_frame || wrong_from >= 0 || settling || file_loader
        || menu_wanted || FindProcess(PAUSE_ID) || OnlineMenu_RollbackOff())
        return;
    start_after = input_frame + TRY_AGAIN;
    if (Rollback_Start())
        guess_after = input_frame + ROLLBACK_WARM_UP;
}

static u32 sound_a, sound_b;
int InputOnline_SoundBefore(u32 a, u32 b)
{
    int i;

    sound_a = a;
    sound_b = b;
    if (!rollback_replaying)
        return 0;
    for (i = 0; i < SOUNDS; i++) {
        int apart = sounds[i].frame - input_frame;

        if (sounds[i].a == a && sounds[i].b == b && apart >= -SAME_SOUND && apart <= SAME_SOUND) {
            input_sound = sounds[i].handle;
            return 1;
        }
    }
    return 0;
}

void InputOnline_SoundAfter(int handle)
{
    input_sound = handle;
    if (input_state != RUNNING)
        return;
    sounds[next_sound].frame = input_frame;
    sounds[next_sound].a = sound_a;
    sounds[next_sound].b = sound_b;
    sounds[next_sound].handle = handle;
    next_sound = (next_sound + 1) % SOUNDS;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
static void TestRollback(void);
static void TestDraw(void);
#endif

static void SendWhatWasDrawn(void)
{
    if (NOTHING_TO_DRAW)
        return;
    ForgetTextures();
    SendPicture();
}

static int IsBehind(void)
{
    u32 now = Count();
    int late = input_frame + 1 - newest[other];
    int lead = incoming.in_hand - input_delay - (newest[other] - input_frame - incoming.delay);

    if (last_time)
        behind += (int)(now - last_time) - (COUNT_PER_FRAME + COUNT_PER_FRAME / 64);
    last_time = now;
    if (behind < 0 || !ROUND_IS_ON || !Rollback_IsOn() || settling || file_loader || NOTHING_TO_DRAW)
        behind = 0;
    if (behind > MOST_BEHIND * COUNT_PER_FRAME)
        behind = MOST_BEHIND * COUNT_PER_FRAME;
    if (behind < COUNT_PER_FRAME || !Rollback_PictureIsDone() || skipped >= MOST_SKIPPED || lead >= 0 || late >= FramesToGuess()) {
        skipped = 0;
        return 0;
    }
    skipped++;
    input_skips++;
    return 1;
}

void InputOnline_Draw(void)
{
    int played_again = 0;

    if (input_state == RUNNING) {
        if (!Rollback_IsOn())
            StartRollback();
        else if (!ROUND_IS_ON && newest[other] >= input_frame && wrong_from < 0)
            Rollback_Stop();
        if (wrong_from >= 0) {
            if (!picture_skipped && Rollback_IsOn() && !NOTHING_TO_DRAW) {
                SendWhatWasDrawn();
                picture_skipped = 1;
                Event(2, wrong_from);
                return;
            }
            PlayAgainFrom(wrong_from);
            played_again = 1;
        }
        picture_skipped = 0;
        if (NeedsSave() && (!played_again || Rollback_NewestSaved() < input_frame + 1 - MOST_GUESSED)) {
            SendWhatWasDrawn();
            SaveFrame();
        }
#ifdef INPUT_ONLINE_LOCAL_TEST
        TestRollback();
#endif
        if (IsBehind()) {
            ResetDetail();
            SendWhatWasDrawn();
            Rollback_KeepQueue();
            EmptyParticleBuffers();
            PoseFighters();
            Rollback_Done();
            return;
        }
    }
    DrawFrame();
#ifdef INPUT_ONLINE_LOCAL_TEST
    TestDraw();
#endif
}

#define DRAW_CALL           (*(volatile u32 *)0x00122A9C)
#define GAMES_DRAW_CALL     0x0C049A50

void InputOnline_DrawStep(int something_to_draw)
{
    u32 call = DRAW_CALL;

    if (!something_to_draw)
        return;
    if (call == GAMES_DRAW_CALL || (call >> 26) != 3 || input_state == RUNNING || (GAME_FLAGS_4 & ONLINE_FLAG)) {
        InputOnline_Draw();
        return;
    }
    ((void (*)(void))((call & 0x03FFFFFF) << 2))();
}

static void AgreeOnDelay(void)
{
#ifndef INPUT_ONLINE_LOCAL_TEST
    input_chosen_delay = OnlineMenu_Delay();
#endif
    lock_delay = measured_delay;
    if (newest[other] >= 0 && incoming.lock_delay > lock_delay && incoming.lock_delay <= LONGEST_LOCK)
        lock_delay = incoming.lock_delay;
    input_delay = lock_delay;
    if (newest[other] >= 0 && incoming.can_guess) {
        input_delay = lock_delay - (input_chosen_delay ? EASILY_GUESSED : SPARE_FRAMES);
        if (input_delay < input_chosen_delay)
            input_delay = input_chosen_delay;
        if (input_delay < LEAST_DELAY)
            input_delay = LEAST_DELAY;
    } else if (input_delay < input_chosen_delay) {
        input_delay = input_chosen_delay;
    }
    if (input_delay > LONGEST_DELAY)
        input_delay = LONGEST_DELAY;
}

void InputOnline_Frame(void)
{
    PadsForMenu(0);
    if (input_state == LINGERING) {
        SendMessage();
        if (--linger <= 0)
            input_state = OFF;
    }
    if (input_state == STARTING) {
        input_state = RUNNING;
        while (!watching && newest[side] < input_delay - 1)
            buttons[side][++newest[side] % KEPT] = 0;
        counter_offset = FRAME_COUNTER - FIRST_FRAME;
        counter_2_offset = FRAME_COUNTER_2 - FIRST_FRAME;
        FRAME_COUNTER = FRAME_COUNTER_2 = FIRST_FRAME;
        ALTERNATING_COUNTER = 0;
    } else if (input_state == RUNNING) {
        input_frame++;
    }
    if (input_state == RUNNING) {
        if (!watching) {
            u16 now = ReadLocalButtons();

            AgreeOnDelay();
            while (newest[side] < input_frame + input_delay)
                buttons[side][++newest[side] % KEPT] = now;
            WriteMessage();
            SendMessage();
        }
        WaitForOpponent();
    }
    if (input_state == RUNNING) {
        if (input_frame == 0) {
            shared_seed = outgoing.nonce ^ incoming.nonce;
            SeedRandom(shared_seed);
        }
        SumFight();
        CorrectPlaces();
        if (!watching) {
            StayLevel();
            OpenPauseMenu();
        }
    }
    UpdateTimers();
}

void InputOnline_ReadPads(void)
{
    int i;

    if (input_state != RUNNING) {
        ReadPads();
        return;
    }
    if (!rollback_replaying) {
        menu_pressed = menu_presses;
        menu_presses = 0;
    }
    for (i = 0; i < 2; i++) {
        volatile Pad *pad = &PADS[i];
        u16 held = buttons[i][input_frame % KEPT] & ~DONE_LOADING;

        pad->flags = PAD_READY;
        pad->layout = (const void *)DEFAULT_LAYOUT;
        pad->owner = i ? PLAYER_2 : PLAYER_1;
        pad->previous = held_before[i];
        pad->held = held;
        pad->pressed = held & ~held_before[i];
        pad->sticks = STICKS_CENTERED;
        held_before[i] = held;
    }
}

void InputOnline_RunNetwork(void)
{
    if (input_state == RUNNING)
        PumpNetwork();
    else
        RunNetwork();
}

u32 InputOnline_Random(void);
__asm__(
    "    .set push\n"
    "    .set noreorder\n"
    "    .globl InputOnline_Random\n"
    "InputOnline_Random:\n"
    "    j       InputOnline_Roll\n"
    "    lw      $4, 16($29)\n"
    "    .set pop\n");

u32 InputOnline_Roll(u32 asked_from)
{
    u32 *row = rolls[summed % KEPT];
    u32 number;
    int i;

    if (input_state != RUNNING)
        return GameRandom();
    if (++row[0] < ROLL_VALUES)
        row[row[0]] = asked_from;
    roll_sum = roll_sum * 31 + asked_from;

    for (i = 0; i < roller_count && rollers[i].code != asked_from; i++)
        ;
    if (i == ROLLERS) {
        i--;
    } else if (i == roller_count) {
        rollers[i].code = asked_from;
        rollers[i].count = 0;
        roller_count++;
    }
    number = shared_seed + input_frame * 0x9E3779B9u;
    number = (number ^ (number >> 16)) * 0x85EBCA6Bu + asked_from;
    number = (number ^ (number >> 13)) * 0xC2B2AE35u + rollers[i].count++;
    number = (number ^ (number >> 16)) * 0x85EBCA6Bu;
    number = (number ^ (number >> 13)) * 0xC2B2AE35u;
    return number ^ (number >> 16);
}

u32 InputOnline_RollValue(void)
{
    return InputOnline_Roll(0x00242BEC);
}

u32 InputOnline_ParticleRandom(void)
{
    static u32 seed = 1;

    seed = seed * 1103515245u + 12345u;
    return seed >> 1;
}

const char *InputOnline_BarName(int player)
{
    static char names[2][32];
    const char *name;
    int i;

    if (input_state != STARTING && input_state != RUNNING)
        return 0;
    HideSide(0);
    name = OnlineName(player);
    HideSide(1);
    if (!name || !name[0])
        return 0;
    for (i = 0; i < 31 && name[i]; i++)
        names[player][i] = name[i];
    names[player][i] = 0;
    return UpperCase(names[player]);
}

#define STATUS_ID           0x7E20
#define PROCESS_ID          0x7E1F
#define PROCESS_PRIORITY    32
#define STATUS_FONT           5
#define STATUS_LAYER          22
#define STATUS_X              24
#define STATUS_Y              340
#define STATUS_SCALE          0.85f
#define STATUS_FRAMES         15.0f
#define VALUES_IN_LINE        2
#define VALUE_LINES           (VALUES / VALUES_IN_LINE)
#define VALUE_LINE_HEIGHT     20

#define TEXT_LIST           0x0064DF70
#define MOST_TEXTS          512

static void DestroyTexts(int id)
{
    u32 node = WORD(TEXT_LIST), next;
    int i;

    for (i = 0; i < MOST_TEXTS && node; i++, node = next) {
        GameObject *text = (GameObject *)WORD(node);

        next = WORD(node + 4);
        if (text && WORD((u32)text + 4) == WORD(node + 16) && WORD((u32)text + 8) == (u32)id)
            DestroyObject(text);
    }
}

static void StatusProcess(void)
{
    static char text[64];
    GameObject *old;
    int i;

    for (;;) {
        DestroyTexts(STATUS_ID);
        if (input_gave_up)
            FormatText(text, "OPPONENT LOST AT %d", input_frame);
        else if (input_mismatch)
            FormatText(text, "NOT MATCHING SINCE %d  %s%s%s", input_mismatch - 1,
                       input_mismatch_in & 2 ? "P1 " : "", input_mismatch_in & 4 ? "P2 " : "",
                       input_odd_rolls ? "RND" : "");
        else
            FormatText(text, "DELAY %d  BACK %d  WAITS %d  STOPS %d  SAVE %d %d", input_delay, input_backs,
                       input_waits, input_stops, rollback_save_time[0], rollback_save_time[1]);
        old = 0;
        if (!OnlineMenu_NumbersOff() || input_gave_up || input_mismatch)
            old = CreateTextLeft(STATUS_ID, STATUS_FONT, text, STATUS_X, STATUS_Y, STATUS_LAYER);
        if (old) {
            SetTextScale(old, STATUS_SCALE, STATUS_SCALE);
        }
        for (i = 0; i < VALUE_LINES && input_mismatch; i++) {
            const u32 *value = split_values[input_mismatch_in == 4] + i * VALUES_IN_LINE;

            DestroyTexts(STATUS_ID + 1 + i);
            FormatText(text, "%d  %08X %08X", i + 1, value[0], value[1]);
            old = CreateTextLeft(STATUS_ID + 1 + i, STATUS_FONT, text, STATUS_X,
                                 STATUS_Y - (i + 1) * VALUE_LINE_HEIGHT, STATUS_LAYER);
            if (old) {
                SetTextScale(old, STATUS_SCALE, STATUS_SCALE);
            }
        }
        WaitFrames(STATUS_FRAMES);
    }
}

void InputOnline_Tick(void)
{
    if ((input_state == RUNNING || input_gave_up) && !FindProcess(PROCESS_ID))
        CreateProcess(PROCESS_ID, PROCESS_PRIORITY, StatusProcess, 0, 0);
}

#endif
