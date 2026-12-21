/* Endurance state and functions. */
#ifndef ENDURANCE_H
#define ENDURANCE_H

#include "game.h"

#define ENDURANCE_RANDOM_OPPONENTS  14
#define ENDURANCE_TOTAL_OPPONENTS   15      /* 14 random + Blaze */

typedef struct EnduranceRun {
    Player *player;
    Player *cpu;
    int current_opponent;                       /* 0..14 */
    int opponents_defeated;
    int opponents[ENDURANCE_TOTAL_OPPONENTS];   /* enum Character */
    int stages[ENDURANCE_TOTAL_OPPONENTS];      /* enum Stage */
} EnduranceRun;

extern EnduranceRun endurance_run;

void Endurance_StartRun(void);
void Endurance_LoadCurrentOpponent(void);
int  Endurance_IsSinglePlayerSelect(void);
void Endurance_AfterMatchWon(int code, void (*arcade_ladder)(void));

/* endurance_swap.c, next opponent comes in without leaving the fight */
int  Endurance_IsMatchWon(Player *winner, int rounds_needed);
void Endurance_AfterRoundWon(void);
void Endurance_StartRound(void);
void Endurance_ShowFightBanner(void);
void Endurance_RestartRound(int stage_kill);
void Endurance_NewFighterHud(int hud_info, int side);
void Endurance_SaveDeathSpot(Player *loser, Player *player);

/* endurance_drop_in.c */
void Endurance_StartDropIn(Player *player, Player *cpu);

/* endurance_win.c, loser explodes and the blast knocks the winner back */
int  Endurance_WinSequence(void);
int  Endurance_AiSkill(void *brain);
void Endurance_ReadPlayerMoves(void);      /* endurance_ai.c, every frame in Endurance */
int  Endurance_PickString(int unused, int *category, int how);   /* endurance_ai.c */

/* endurance_impossible.c, the secret IMPOSSIBLE difficulty */
extern int Endurance_Impossible;
extern int Endurance_ImpossibleWins;
void Endurance_SetOption(int option, int value);
int  Endurance_GetOption(int option);
const char *Endurance_FindString(void *strings, const char *key);
int  Endurance_ToughAi(void);
int  Endurance_ComboAi(void);
int  Endurance_PickPlan(volatile int *brain);      /* endurance_ai.c, hooked at 0x0024B11C */
int  Endurance_Difficulty(void);
int  Endurance_ImpossibleRun(void);
void Endurance_ImpossibleDrift(void);
int  Endurance_ImpossibleRoundsLeft(void);
int  Endurance_RejuvenateAtRoundStart(void);

/* endurance_banners.c, all the Wii's Endurance HUD stuff, announcer names, skulls */
void Endurance_ShowDefeated(int defeated);
void Endurance_ShowResults(int defeated, int opponent_index);
void Endurance_ShowName(Player *player, int wait_before, int hold);
void Endurance_ShowTitleCard(Player *opponent);    /* opponent 0 = just the card */
void Endurance_StartTitleCard(void);
int Endurance_FinishTitleCard(void);
void Endurance_StartLoadTitle(void);    /* ENDURANCE over the loading screen's ARMAGEDDON */
void Endurance_EndLoadTitle(void);
void Endurance_LoadArt(void);
void Endurance_StartRejuvenateText(void);
int  Endurance_StepRejuvenateText(void);
void Endurance_DrawSkulls(Player *player, int x, int y, int flipped);
void Endurance_RemoveAllSkulls(void);
void Endurance_SkullsHook(Player *player, int slot, int x, int y, int flipped);

/* endurance_drop_in.c, set once the drop-in / the player's wait is done */
extern volatile int Endurance_DropInFinished, Endurance_PlayerReady, Endurance_DropInMayShow;
extern Fighter *volatile Endurance_HiddenFighter;

/* endurance_banners.c, gives Konquest back the 2 font entries Endurance borrows */
void Endurance_ReturnFonts(void);

/* endurance_win.c, plays an effect from a fighter's effect library at a bone */
void Endurance_EffectAtBone(const char *name, int bank, void *body, int bone, Vector3 *offset);

/* endurance_timer.c, counts up and carries over */
int  Endurance_TimerTick(void);
void Endurance_KeepTimer(int seconds, int frames, int timer_off);
void Endurance_HoldTimer(void);
void Endurance_RestoreHeldTimer(void);
void Endurance_ReleaseTimer(void);

/* endurance_trace.c, debug log, read over PINE */
void Trace_Start(void);
void Trace(int step);
enum {
    TRACE_SWAP_START = 1, TRACE_OLD_REMOVED, TRACE_NEW_CREATED, TRACE_FILES_LOADED,
    TRACE_LINKED, TRACE_ON_LEVEL, TRACE_DROP_IN_STARTED, TRACE_ROUND_RESTARTED,
    TRACE_ROUND_OVER_CLEARED, TRACE_SWAP_END,
    TRACE_DROP_IN_BEGIN = 20, TRACE_DROP_IN_LANDED, TRACE_DROP_IN_SPACED, TRACE_DROP_IN_END,
    TRACE_PLAYER_WAIT = 30, TRACE_PLAYER_SPACED, TRACE_PLAYER_RELEASED,
    TRACE_WAITING = 40, TRACE_ROUND_START, TRACE_BANNER_FRAME,
    TRACE_WIN_START = 50, TRACE_WIN_EXPLODED, TRACE_WIN_DONE, TRACE_REJUVENATE,
    TRACE_MENU_START = 60, TRACE_MENU_SELECTED, TRACE_MENU_COMMON, TRACE_MENU_MAIN_MENU,
    TRACE_MENU_SCENE, TRACE_MENU_FINISHED, TRACE_MENU_DONE
};

#endif
