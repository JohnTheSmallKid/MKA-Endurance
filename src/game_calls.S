    .set noreorder
    .text

    .globl  Game_PlayAnimation
Game_PlayAnimation:
    mov.s   $f12, $f14
    j       0x001EB9C0
    mov.s   $f13, $f15

    .globl  Game_PlayAnimationBlended
Game_PlayAnimationBlended:
    j       0x001EBA10
    mov.s   $f12, $f14

    .equ    LANGUAGE_STRINGS, 93
    .globl  Language_String
Language_String:
    li      $2, 1
    bne     $4, $2, 1f
    sltiu   $2, $5, LANGUAGE_STRINGS
    beqz    $2, 1f
    lw      $3, Language_Texts
    li      $2, LANGUAGE_STRINGS
    mult    $3, $2
    mflo    $3
    addu    $5, $5, $3
1:  addiu   $sp, $sp, -0x30
    j       0x00215818
    sd      $31, 0x20($sp)

    .globl  Game_PutInStageLevel
Game_PutInStageLevel:
    j       0x0021D910
    mov.s   $f12, $f14

    .globl  Game_ShakeCamera
Game_ShakeCamera:
    j       0x0017E9D0
    mov.s   $f12, $f13

    .globl  Game_HitOpponentWithReaction
Game_HitOpponentWithReaction:
    j       0x00206CF0
    mov.s   $f12, $f14

    .globl  Game_PlaceEffect
Game_PlaceEffect:
    mov.s   $f12, $f14
    mov.s   $f13, $f15
    j       0x002F96B0
    mov.s   $f14, $f16

    .globl  Game_ThrowBodyPart
Game_ThrowBodyPart:
    lwc1    $f12, 0($sp)
    lwc1    $f13, 8($sp)
    j       0x0026B630
    lwc1    $f14, 16($sp)

    .globl  Game_SetTextScale
Game_SetTextScale:
    mov.s   $f12, $f13
    j       0x0016F260
    mov.s   $f13, $f14

    .globl  Game_ContinueAs
Game_ContinueAs:
    jr      $a1
    mtc1    $zero, $f12

    .globl  Game_StartSound
Game_StartSound:
    j       0x00315C70
    mov.s   $f12, $f17

    .globl  Game_AnimateObject
Game_AnimateObject:
    j       0x00141A90
    mov.s   $f12, $f18

    .globl  Game_PlayFighterAnimation
Game_PlayFighterAnimation:
    j       0x001EBA10
    mov.s   $f12, $f14

#ifdef INPUT_ONLINE
    .globl  OnStack
    .ent    OnStack
OnStack:
    addiu   $sp, $sp, -32
    sd      $ra, 0($sp)
    sd      $16, 8($sp)
    move    $16, $sp
    jalr    $4
    move    $sp, $5
    move    $sp, $16
    ld      $ra, 0($sp)
    ld      $16, 8($sp)
    jr      $ra
    addiu   $sp, $sp, 32
    .end    OnStack

    .macro original name, address, first, second
    .globl  Original_\name
Original_\name:
    .word   \first, \second
    j       \address + 8
    nop
    .endm

    original LoadCopy, 0x00199B30, 0x27BDFF60, 0x3C02006A
    original LoadCopy2, 0x00199F60, 0x27BDFF90, 0x3C02006A
    original LoadSome, 0x0019A800, 0x27BDFFC0, 0x3C02006A
    original WaitForSection, 0x0019AA30, 0x27BDFFD0, 0x3C02006A
    original WaitForSection2, 0x0019B3E0, 0x27BDFFE0, 0x3085FFFF
    original WaitForSounds, 0x0012ABD0, 0x27BDFFE0, 0x3C04005A
    original DrawThing, 0x001AD8C0, 0x27BDFFD0, 0xFFBF0020
    original PlaySound, 0x00315C70, 0x27BDFF70, 0xFFBF0070

    .globl  InputOnline_PlaySound
InputOnline_PlaySound:
    addiu   $sp, $sp, -80
    sd      $ra, 0($sp)
    sd      $4, 8($sp)
    sd      $5, 16($sp)
    sd      $6, 24($sp)
    sd      $7, 32($sp)
    sd      $8, 40($sp)
    jal     InputOnline_SoundBefore
    swc1    $f12, 48($sp)
    bnez    $2, sound_done
    nop
    ld      $4, 8($sp)
    ld      $5, 16($sp)
    ld      $6, 24($sp)
    ld      $7, 32($sp)
    ld      $8, 40($sp)
    jal     Original_PlaySound
    lwc1    $f12, 48($sp)
    move    $4, $2
    ld      $5, 8($sp)
    jal     InputOnline_SoundAfter
    ld      $6, 16($sp)
sound_done:
    ld      $ra, 0($sp)
    lw      $2, input_sound
    jr      $ra
    addiu   $sp, $sp, 80

    .macro room_name name, register
    .globl  Rooms_\name
Rooms_\name:
    addiu   $sp, $sp, -80
    sd      $ra, 0($sp)
    sd      $4, 8($sp)
    sd      $5, 16($sp)
    sd      $6, 24($sp)
    sd      $7, 32($sp)
    sd      $8, 40($sp)
    sd      $9, 48($sp)
    sd      $25, 56($sp)
    jal     Rooms_Name
    move    $4, $\register
    ld      $ra, 0($sp)
    ld      $4, 8($sp)
    ld      $5, 16($sp)
    ld      $6, 24($sp)
    ld      $7, 32($sp)
    ld      $8, 40($sp)
    ld      $9, 48($sp)
    ld      $25, 56($sp)
    addiu   $sp, $sp, 80
    .endm

    room_name Copy, 5
    j       0x001DF378
    move    $5, $2
    room_name Title, 5
    jr      $25
    move    $5, $2
    room_name Line, 8
    j       0x001DE4B0
    move    $8, $2

    .globl  Draw_Step
Draw_Step:
    jal     InputOnline_DrawStep
    move    $4, $2
    j       0x00122AA8
    nop

    .macro before name, address, function
    .globl  Before_\name
Before_\name:
    addiu   $sp, $sp, -64
    sd      $ra, 0($sp)
    sd      $4, 8($sp)
    sd      $5, 16($sp)
    sd      $6, 24($sp)
    jal     \function
    sd      $7, 32($sp)
    ld      $ra, 0($sp)
    ld      $4, 8($sp)
    ld      $5, 16($sp)
    ld      $6, 24($sp)
    ld      $7, 32($sp)
    j       \address
    addiu   $sp, $sp, 64
    .endm

    before AddFile, 0x0019C010, Rollback_BeforeFile
    before UnlinkUsed, 0x0042C270, Rollback_BeforeHeapChange
    before LinkUsed, 0x0042C2C0, Rollback_BeforeHeapChange
    before FreeFixed, 0x0042A6A0, Rollback_BeforeFree
    before FreeFixed2, 0x0042B090, Rollback_BeforeFree
    before FreeBlock, 0x0042BA50, Rollback_BeforeFree
    before UnlinkFree, 0x0042B7A0, Rollback_BeforeHeapChange
    before ReplaceFree, 0x0042B800, Rollback_BeforeHeapChange
    before AddFirst, 0x0042B8B0, Rollback_BeforeHeapChange
    before AddLast, 0x0042B980, Rollback_BeforeHeapChange
    before AddBetween, 0x0042B690, Rollback_BeforeHeapChange
    before FindPlace, 0x0042B700, Rollback_BeforeHeapChange
    before Merge, 0x0042B510, Rollback_BeforeHeapChange
    before Allocate, 0x0042BB00, Rollback_BeforeAllocation
    before AllocateFixed, 0x0042A750, Rollback_BeforeAllocation
    before AllocateFixed2, 0x0042B140, Rollback_BeforeAllocation
#endif
