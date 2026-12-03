/*
 * Wrappers for calling game functions that take floats after ints.
 *
 * The game was built with EABI, so ints go in $a0-$a7 and floats go in
 * $f12, $f13, $f14... in whatever order they show up. gcc (n32)
 * gives every argument a numbered slot instead, so if a float is the 3rd
 * argument it lands in $f14, and anything past the 8th goes on the stack.
 * Can't just build with EABI either because then the stack is only 8 byte
 * aligned and the game saves registers with 16 byte stores.
 *
 * So each stub takes the args the way gcc passes them, moves the
 * floats where the game expects them, and jumps into the game function
 * (which returns straight to whoever called). game.h declares these under
 * the game functions' names.
 */

    .set noreorder
    .text

/* PlayAnimation(anim, flags, speed, start_frame): 0x001EB9C0 */
    .globl  Game_PlayAnimation
Game_PlayAnimation:
    mov.s   $f12, $f14
    j       0x001EB9C0
    mov.s   $f13, $f15

/* PlayAnimationBlended(anim, flags, blend): 0x001EBA10 */
    .globl  Game_PlayAnimationBlended
Game_PlayAnimationBlended:
    j       0x001EBA10
    mov.s   $f12, $f14

/* PutInStageLevel(level_object, shadow, floor): 0x0021D910 */
    .globl  Game_PutInStageLevel
Game_PutInStageLevel:
    j       0x0021D910
    mov.s   $f12, $f14

/* ShakeCamera(strength, amount): 0x0017E9D0 */
    .globl  Game_ShakeCamera
Game_ShakeCamera:
    j       0x0017E9D0
    mov.s   $f12, $f13

/* HitOpponentWithReaction(reaction, flags, amount): 0x00206CF0 */
    .globl  Game_HitOpponentWithReaction
Game_HitOpponentWithReaction:
    j       0x00206CF0
    mov.s   $f12, $f14

/* PlaceEffect(effect, how, x, y, z): 0x002F96B0 */
    .globl  Game_PlaceEffect
Game_PlaceEffect:
    mov.s   $f12, $f14
    mov.s   $f13, $f15
    j       0x002F96B0
    mov.s   $f14, $f16

/* ThrowBodyPart(body, bone, position, set, a4, a5, lifetime, a7,
 *               spin, a9, a10): 0x0026B630. The 3 floats are args 9-11,
 * which gcc puts on the stack (8 bytes each). */
    .globl  Game_ThrowBodyPart
Game_ThrowBodyPart:
    lwc1    $f12, 0($sp)
    lwc1    $f13, 8($sp)
    j       0x0026B630
    lwc1    $f14, 16($sp)

/* SetTextScale(text, x, y): 0x0016F260 */
    .globl  Game_SetTextScale
Game_SetTextScale:
    mov.s   $f12, $f13
    j       0x0016F260
    mov.s   $f13, $f14

/* Makes the running process continue at a different function after `delay`
 * frames. It's the process's 9th method, (function, delay in $f12). */
    .globl  Game_ContinueAs
Game_ContinueAs:
    jr      $a1                     /* $a0 = function, $a1 = the method */
    mtc1    $zero, $f12             /* delay 0 */
