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

    .globl  Game_PlayFighterAnimation
Game_PlayFighterAnimation:
    j       0x001EBA10
    mov.s   $f12, $f14
