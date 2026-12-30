#ifndef SHARED_H
#define SHARED_H

#define GetGameMode             ((int (*)(void))0x00185CB0)

#define KillProcesses           ((void (*)(int id))0x0012EDC0)

#define CURRENT_STAGE           (*(volatile int *)0x00660094)
#define STAGE_RECORD            (*(int *volatile *)0x0066008C)
#define ROUND_ONE_TUNE          18
#define FINISH_HIM_TUNE         21
#define END_TUNE                22
#define FIGHT_CAMERA            (*(char *volatile *)0x0069EAE0)

#define SCRIPT_ARGS             (*(int **)0x0064E808)
#define SCRIPT_RESULT           (*(int **)0x0064E80C)

#define PAD_HELD(pad)           (*(volatile unsigned int *)(0x0066025C + 0x20 * (pad)))

#define SelectArchive(table)    ((void (*)(void *))0x0026F070)(table)
#define FindGroupInArchive(name) ((void *(*)(const char *))0x0026EC40)(name)
#define FinishLoading(pool)     ((void (*)(int))0x0019B3E0)(pool)
#define LOADED_FILES            (*(char **)0x0069F10C)

static inline int IsPointer(const void *p)
{
    unsigned int a = (unsigned int)p;
    return a >= 0x00100000 && a < 0x02000000;
}

#define IsAnimation(p)          (IsPointer(p) && (p)[0] == 'M' && (p)[1] == 'K' && (p)[2] == 'A')

static inline int SameText(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

#endif
