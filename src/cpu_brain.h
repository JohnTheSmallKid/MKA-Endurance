#ifndef CPU_BRAIN_H
#define CPU_BRAIN_H

#define BRAIN_OF_SIDE(side)     ((volatile int *)((side) ? 0x006B32D0 : 0x006B3430))
#define BRAIN_PLAN_UNTIL        9
#define BRAIN_DISTANCE(brain)   (*(volatile float *)&(brain)[13])
#define BRAIN_ACTING            28
#define AI_FRAME_COUNTER        (*(volatile int *)0x0064DEB0)

#define FIGHTER_ANIMATION(f)    (*(const char *volatile *)((char *)(f) + 0xB50))

#define WORD(p, offset)         (*(volatile int *)((char *)(p) + (offset)))

#endif
