/*
 * Small asm hooks that jump from the game into the Endurance code.
 * Each one gets jumped to from a patched instruction in SLUS_214.10.
 * These have to be asm because they pick up in the middle of the game's
 * own functions and use their registers. The real logic is in the C files.
 * The ..._check naming is ermaccer's, from MKDHook's generic_asm.s.
 */

#include "game_addresses.h"

    .set noreorder              /* delay slots filled by hand */
    .text

/*
 * Main menu: Kombat -> Endurance.
 * Comes from entry 11 of MainMenu_HandleChoice's jump table.
 * Same thing the Practice option does, just with the Endurance game mode
 * (the Wii does it the same way at mk7.dol 0x800A1D38).
 */
    .globl  main_menu_endurance_case
main_menu_endurance_case:
    jal     ADDR_SET_GAME_MODE
    li      $a0, GAME_MODE_ENDURANCE        /* delay slot, runs before the call */

    /* jump back into the Practice case right after its SetGameMode call:
     * online check, menu rotation counter, then character select */
    j       ADDR_PRACTICE_CASE_AFTER_SET_MODE
    nop

/*
 * Character select, after both fighters are picked.
 * Comes from 0x0018B860, which used to be "branch to 0x0018B998" for every
 * mode besides Practice, Arcade and Versus. $a1 is the game mode here.
 *
 *     if (mode == ENDURANCE) Endurance_StartRun();   // sets up the run, starts the fight
 *     continue at 0x0018B998
 */
    .globl  character_select_endurance_check
character_select_endurance_check:
    li      $v0, GAME_MODE_ENDURANCE
    bne     $a1, $v0, 1f
    nop
    jal     Endurance_StartRun
    nop
1:
    j       ADDR_CHARACTER_SELECT_AFTER_FIGHT_START
    nop

/*
 * End of round, "did the winner win the match?".
 * Comes from 0x00167348 (jal, $a0 = winner's Player set in the delay slot).
 * $v1 is how many rounds you need to win. Returns 1/0 in $v0.
 */
    .globl  fight_end_match_won_check
fight_end_match_won_check:
    j       Endurance_IsMatchWon
    move    $a1, $v1                        /* delay slot, rounds needed */

/*
 * ShowFighter (0x00132A50) starts here now (its first 2
 * instructions moved down below). When the next opponent gets swapped in they're
 * created hidden, but the game kept showing them again from its own stuff
 * (their startup process, the round setup, startup process 0x00133A00) and
 * you'd see a T-pose for a frame. Hiding them again after that was always a
 * race that couldn't be won, so instead showing *that* fighter just does nothing
 * until the drop-in clears Endurance_HiddenFighter.
 */
    .globl  show_fighter_hook
show_fighter_hook:
    lui     $t9, %hi(Endurance_HiddenFighter)
    lw      $t9, %lo(Endurance_HiddenFighter)($t9)
    beq     $a0, $t9, 1f
    nop
    addiu   $sp, $sp, -0x20                 /* ShowFighter's first 2 instructions */
    j       0x00132A58
    sd      $ra, 0x10($sp)                  /* delay slot */
1:
    jr      $ra
    nop

/*
 * Loading screen setup (0x001688F0). Modes with no loading screens branched
 * from 0x001689C4 to 0x00168B94. Now it comes here (j, nop) with $a0 = game
 * mode and the loader's object at 0x2C($sp):
 *
 *     if (mode == ENDURANCE) Endurance_SetLoadScreens(loader);
 *     continue at 0x00168B94
 */
    .globl  load_screen_endurance_check
load_screen_endurance_check:
    li      $v0, GAME_MODE_ENDURANCE
    bne     $a0, $v0, 1f
    nop
    jal     Endurance_SetLoadScreens
    lw      $a0, 0x2C($sp)                  /* delay slot, the loader's object */
1:
    j       0x00168B94
    nop

/*
 * Round start for every round after the first, the pause before the banner.
 * The game waits 90 frames here (0x00169DA4: $v0 = current process, stores
 * 90.0 as the wait and calls its wait method). Comes from 0x00169DA8 (jal,
 * nop in the delay slot) where "lui $v1, 0x42b4 / sw $v1, -0x6198($gp)" used
 * to be, and stores whatever wait Endurance_RoundStartPause returns instead.
 * Has to keep $v0 since the game uses it right after.
 */
    .globl  round_start_pause
round_start_pause:
    addiu   $sp, $sp, -32
    sd      $ra, 0($sp)
    sd      $v0, 16($sp)
    jal     Endurance_RoundStartPause       /* returns the wait as float bits */
    nop
    sw      $v0, -0x6198($gp)
    ld      $v0, 16($sp)
    ld      $ra, 0($sp)
    jr      $ra
    addiu   $sp, $sp, 32
