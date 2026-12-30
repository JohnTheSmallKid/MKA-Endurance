#include "game_addresses.h"

    .set noreorder
    .text

    .globl  main_menu_endurance_case
main_menu_endurance_case:
    jal     ADDR_SET_GAME_MODE
    li      $a0, GAME_MODE_ENDURANCE

    j       ADDR_PRACTICE_CASE_AFTER_SET_MODE
    nop

    .globl  endurance_player_select
endurance_player_select:
    li      $v0, GAME_MODE_ENDURANCE
    bne     $a1, $v0, 1f
    nop
    jal     Endurance_StartRun
    nop
1:
    j       ADDR_CHARACTER_SELECT_AFTER_FIGHT_START
    nop

    .globl  endurance_after_fight
endurance_after_fight:
    j       Endurance_IsMatchWon
    move    $a1, $v1

    .globl  show_fighter_hook
show_fighter_hook:
    lui     $t9, %hi(Endurance_HiddenFighter)
    lw      $t9, %lo(Endurance_HiddenFighter)($t9)
    beq     $a0, $t9, 1f
    nop
    addiu   $sp, $sp, -0x20
    j       0x00132A58
    sd      $ra, 0x10($sp)
1:
    jr      $ra
    nop

    .globl  endurance_loading_screen
endurance_loading_screen:
    li      $v0, GAME_MODE_ENDURANCE
    bne     $a0, $v0, 1f
    nop
    jal     Endurance_SetLoadScreens
    lw      $a0, 0x2C($sp)
1:
    j       0x00168B94
    nop

    .globl  round_start_pause
round_start_pause:
    addiu   $sp, $sp, -32
    sd      $ra, 0($sp)
    sd      $v0, 16($sp)
    jal     Endurance_RoundStartPause
    nop
    sw      $v0, -0x6198($gp)
    ld      $v0, 16($sp)
    ld      $ra, 0($sp)
    jr      $ra
    addiu   $sp, $sp, 32

    .globl  look_archive_player
look_archive_player:
    j       Restored_SelectFighterArchive
    move    $a1, $s0

    .globl  look_archive_fighter
look_archive_fighter:
    j       Restored_SelectFighterArchive
    lw      $a1, 0x18($s0)

    .globl  look_archive_side
look_archive_side:
    j       Restored_SelectSideArchive
    move    $a1, $s2

    .macro  KEEP_ARGUMENTS
    addiu   $sp, $sp, -64
    sd      $ra, 0($sp)
    sd      $a0, 8($sp)
    sd      $a1, 16($sp)
    sd      $a2, 24($sp)
    sd      $a3, 32($sp)
    sd      $8, 40($sp)
    sd      $9, 48($sp)
    .endm

    .macro  GET_ARGUMENTS
    ld      $ra, 0($sp)
    ld      $a0, 8($sp)
    ld      $a1, 16($sp)
    ld      $a2, 24($sp)
    ld      $a3, 32($sp)
    ld      $8, 40($sp)
    ld      $9, 48($sp)
    .endm

    .globl  look_bar_name_1
look_bar_name_1:
    KEEP_ARGUMENTS
    sd      $v1, 56($sp)
    move    $a1, $v0
    jal     Restored_BarName
    li      $a0, 0
    GET_ARGUMENTS
    ld      $v1, 56($sp)
    move    $a2, $v0
    jr      $ra
    addiu   $sp, $sp, 64

    .globl  look_bar_name_2
look_bar_name_2:
    KEEP_ARGUMENTS
    move    $a1, $a2
    jal     Restored_BarName
    li      $a0, 1
    GET_ARGUMENTS
    move    $a2, $v0
    j       0x0016F800
    addiu   $sp, $sp, 64

    .globl  look_pick_call
look_pick_call:
    KEEP_ARGUMENTS
    move    $a0, $s4
1:
    jal     Restored_PickCall
    move    $a1, $s0
    move    $s0, $v0
    GET_ARGUMENTS
    j       0x0012DE80
    addiu   $sp, $sp, 64

    .globl  look_pick_call_online
look_pick_call_online:
    KEEP_ARGUMENTS
    b       1b
    move    $a0, $s1

    .globl  endurance_hit_lands
endurance_hit_lands:
    addiu   $sp, $sp, -32
    sd      $ra, 16($sp)
    move    $a0, $s4
    jal     Endurance_HitLands
    move    $a1, $s7
    move    $v1, $v0
    li      $v0, 0x203
    ld      $ra, 16($sp)
    jr      $ra
    addiu   $sp, $sp, 32
