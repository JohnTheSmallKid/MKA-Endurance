#ifndef SELECT_SCREEN_H
#define SELECT_SCREEN_H

#define PLAYER_1                ((char *)0x0066012C)
#define PLAYER_2                ((char *)0x00660174)
#define PLAYER_COSTUME(p)       (*(volatile unsigned char *)((p) + 0x14))
#define PLAYER_CHARACTER(p)     (*(volatile int *)((p) + 0x2C))

#define SELECT_SCREEN           (*(char *volatile *)0x00794D74)
#define ON_CHARACTER(side)      (*(volatile int *)(SELECT_SCREEN + ((side) ? 72 : 28)))

#endif
